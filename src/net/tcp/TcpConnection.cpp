#include "reactornet/net/tcp/TcpConnection.h"
#include "reactornet/net/tcp/Buffer.h"
#include "reactornet/common/log.h"
#include "reactornet/net/reactor/EventLoop.h"

#include <unistd.h>
#include <cerrno>
#include <utility>
#include <cstring>
#include <memory>
#include <sys/types.h>
#include <sys/socket.h>

TcpConnection::TcpConnection(EventLoop* loop, int connfd)
    : eventLoop_(loop),
      socket_(connfd),
      channel_(loop, connfd),
      state_(State::Connecting)
{
    socket_.setNonBlocking();
    socket_.setCloseOnExec();

    channel_.setReadCallback([this] {
        handleRead();
    });

    channel_.setWriteCallback([this] {
        handleWrite();
    });

    channel_.setCloseCallback([this] {
        handleClose();
    });

    channel_.setErrorCallback([this] {
        handleChannelError();
    });
}

void TcpConnection::setMessageCallback(MessageCallback callback)
{
    messageCallback_ = std::move(callback);
}

void TcpConnection::setCloseCallback(CloseCallback callback)
{
    closeCallback_ = std::move(callback);
}

void TcpConnection::setWriteCompleteCallback(WriteCompleteCallback callback)
{
    writeCompleteCallback_ = std::move(callback);
}

void TcpConnection::setConnectionCallback(ConnectionCallback callback)
{
    connectionCallback_ = std::move(callback);
}

bool TcpConnection::connected() const
{
    return state_.load(std::memory_order_acquire) == State::Connected;
}

void TcpConnection::setMaxInputBufferSize(std::size_t MaxInputBufferSize)
{
       maxInputBufferSize_ = MaxInputBufferSize;
}

/**
 * 在事件循环中发送数据
 * @param message 要发送的消息内容
 */
void TcpConnection::sendInLoop(const std::string& message)
{
    // 如果消息为空，直接返回
    if (message.empty())
      {
         return;
      }

    std::size_t writeLength = 0;  // 已写入的字节数
    // 如果输出缓冲区中没有可读数据
    if(outputBuffer_.readable() == 0)
    {

        // 尝试直接写入数据
         while (true)
       {
              // 使用系统调用write写入数据
              ssize_t n = ::write(
                                 socket_.getSocketFd(),  // socket文件描述符
                                 message.data(),        // 消息数据
                                 message.size());        // 消息大小

              // 如果写入成功
              if (n > 0)
                 {
                   writeLength = static_cast<std::size_t>(n);  // 更新已写入字节数
                   break;  // 退出循环
                 }

              // 如果写入字节数为0
              if (n == 0)
                {
                    break;  // 退出循环
                }

             int savedErrno = errno;  // 保存错误码

             // 如果是被信号中断
             if (savedErrno == EINTR)
               {
                 continue;  // 继续尝试写入
               }

            // 如果是暂时不可写
            if (savedErrno == EAGAIN ||
                savedErrno == EWOULDBLOCK)
             {
               break;  // 退出循环
             }

              // 处理其他错误
              handleError(savedErrno);
              handleClose();  // 关闭连接
              return;  // 直接返回
        }

    }
        
    // 如果还有未写完的数据
       if(writeLength < message.size())
       {
           // 将剩余数据添加到输出缓冲区
           outputBuffer_.append(message.c_str() + writeLength, message.size() - writeLength);

           // 如果当前channel没有设置写事件
           if (!channel_.isWriting())
            {
              // 启用写事件，以便在下次事件循环中继续发送剩余数据
              channel_.enableWriting();
            }
       }

       // 如果所有数据都已写入完成
       if (writeLength == message.size())
        {
            // 如果设置了写完成回调函数
            if (writeCompleteCallback_)
               {
                 // 调用写完成回调
                 writeCompleteCallback_(*this);
                }

                return;  // 直接返回
        }
  
}


void TcpConnection::send(const std::string& message)
{
    // send 是暴露给上层业务使用的发送接口。
    // 它可能被当前连接所属的 Reactor 线程调用，
    // 也可能被其他线程调用，例如业务线程或其他 EventLoop 线程。
    //
    // 设计原则：
    // TcpConnection 绑定在某一个 EventLoop 上，
    // 该连接的 fd 读写、Channel 修改、输出缓冲区操作都应该在所属 EventLoop 线程内串行执行。
    // 因此 send() 本身只负责判断当前线程环境，
    // 真正的发送逻辑统一交给 sendInLoop() 执行。

    // 如果连接已经不是 Connected 状态，说明连接正在关闭或已经关闭，
    // 此时不再允许发送数据，直接返回。
    if (state_.load(std::memory_order_acquire) != State::Connected)
    {
        return;
    }

    // 如果当前线程就是该连接所属的 EventLoop 线程，
    // 可以直接调用 sendInLoop()。
    // sendInLoop() 内部会尝试非阻塞写 socket，
    // 如果一次没有写完，则把剩余数据追加到输出缓冲区，
    // 并关注 EPOLLOUT 事件，等待后续可写时继续发送。
    if (eventLoop_->isInLoopThread())
    {
        sendInLoop(message);
    }
    else
    {
        // 如果当前线程不是该连接所属的 EventLoop 线程，
        // 不能直接操作该连接的 fd、Channel 和 outputBuffer_，
        // 否则会破坏 one-loop-per-thread 模型下的线程安全性。
        //
        // 这里通过 shared_from_this() 获取当前连接对象的 shared_ptr，
        // 并在 lambda 中按值捕获 self，保证异步任务被 EventLoop 执行前，
        // TcpConnection 对象不会提前析构。
        auto self = shared_from_this();

        // 将发送任务投递到连接所属 EventLoop 的任务队列中。
        // queueInLoop() 会在必要时通过 eventfd 唤醒目标 EventLoop，
        // 使其从 epoll_wait 中返回并执行该任务。
        eventLoop_->queueInLoop([self, message] {
            // 任务真正执行时，连接状态可能已经发生变化。
            // 因此需要再次检查连接是否仍然处于 Connected 状态，
            // 避免对已经关闭或正在销毁的连接执行发送操作。
            if (self->state_.load(std::memory_order_acquire) == State::Connected)
            {
                // 在连接所属 EventLoop 线程中执行真正的发送逻辑。
                self->sendInLoop(message);
            }
        });
    }
}

/**
 * 处理TCP连接的读取事件
 * 当socket上有数据可读时调用此函数
 * 该函数会循环读取数据直到没有数据可读或发生错误
 */
void TcpConnection::handleRead()
{
    bool hasData = false; // 标记是否读取到了数据

    while (true) // 循环读取数据
    {
        int savedErrno = 0; // 保存错误码

        // 从socket读取数据到输入缓冲区
        ssize_t n = inputBuffer_.readFd(socket_.getSocketFd(), &savedErrno);

        if (n > 0) // 成功读取到数据
         {
           hasData = true; // 标记已读取到数据

           // 检查输入缓冲区大小是否超过限制
           if (maxInputBufferSize_ > 0 &&
               inputBuffer_.readable() > maxInputBufferSize_)
           {
              // 超过限制则关闭连接
              handleClose();
              return;
           }

              continue; // 继续读取
         }

        if (n == 0) // 对方关闭连接
        {
            handleClose();
            return;
        }

        if (savedErrno == EINTR) // 被信号中断
        {
            continue; // 继续读取
        }

        if (savedErrno == EAGAIN || savedErrno == EWOULDBLOCK) // 暂时没有数据可读
        {
            break; // 退出循环
        }

        // 处理其他错误
        handleError(savedErrno);
        handleClose();
        return;
    }
    
    // 如果读取到了数据，刷新连接定时器
    if (hasData)
    {
      refreshConnectionTimer();
    }

    // 如果有数据且回调函数存在，则调用回调函数处理数据
    if (hasData && messageCallback_)
    {
        messageCallback_(shared_from_this(), &inputBuffer_);
    }
}

void TcpConnection::handleWrite()
{

    if (state_.load(std::memory_order_acquire) == State::Disconnected)
    {
        return;
    }
    
    while (outputBuffer_.readable() > 0)
    {
        ssize_t n = ::write(
            socket_.getSocketFd(),
            outputBuffer_.peek(),
            outputBuffer_.readable());

        if (n > 0)
        {
            outputBuffer_.retrieve(static_cast<size_t>(n));

            if (outputBuffer_.readable() == 0)
            {
                channel_.disableWriting();

                if (writeCompleteCallback_)
                {
                    writeCompleteCallback_(*this);
                }
                
                if (state_.load(std::memory_order_acquire) == State::Disconnecting)
                {
                   shutdownInLoop();
                }

                break;
            }
        }
        else if (n < 0)
        {
            int saved_errno = errno;
            if (saved_errno == EINTR)
            {
                continue;
            }

            if (saved_errno == EAGAIN || saved_errno == EWOULDBLOCK)
            {
                break;
            }

            handleError(saved_errno);
            handleClose();
            break;
        }
        else
        {
            break;
        }
    }
}

int TcpConnection::getSocketFd() const
{
    return socket_.getSocketFd();
}

EventLoop* TcpConnection::getLoop() const
{
    return eventLoop_;
}


/**
 * @brief 处理TCP连接关闭的函数
 * 
 * 该函数负责处理TCP连接的关闭流程，包括状态更新、定时器取消、事件禁用以及回调函数的执行
 */
void TcpConnection::handleClose()
{
    // 检查连接状态是否已经为已断开状态
    // 如果已经断开，则直接返回，不做处理
    if (state_.load(std::memory_order_acquire) == State::Disconnected)
    {
        return;
    }

    // 将连接状态更新为已断开状态
    // 使用memory_order_release确保状态更新对其他线程立即可见
    state_.store(State::Disconnected, std::memory_order_release);

    // 取消连接相关的定时器
    // 防止定时器触发回调导致不必要的操作
    cancelConnectionTimer();

    // 禁用Channel上的所有事件监听
    // 防止在连接关闭后仍有事件被处理
    channel_.disableAll();

    // 检查是否存在关闭回调函数
    // 如果存在，则执行回调函数，通知连接关闭事件
    if (closeCallback_)
    {
        closeCallback_(*this);
    }
}

/**
 * 处理TCP连接通道中的错误情况
 * 通过获取套接字错误状态来判断并处理错误
 */
void TcpConnection::handleChannelError()
{
    int socketError = 0;           // 用于存储获取到的套接字错误码
    socklen_t len = sizeof(socketError);  // 错误码变量的长度

    // 获取套接字的错误状态
    if (::getsockopt(
            socket_.getSocketFd(),  // 套接字文件描述符
            SOL_SOCKET,            // 套接字层选项
            SO_ERROR,              // 获取错误状态
            &socketError,          // 存储错误码的变量
            &len) < 0)             // 调用失败时返回-1
    {
        int savedErrno = errno;     // 保存系统错误码
        handleError(savedErrno);    // 处理错误
        return;                    // 提前返回
    }

    // 如果获取到的错误码不为0，表示存在错误
    if (socketError != 0)
    {
        handleError(socketError);   // 处理错误
    }
}

/**
 * 处理TCP连接中的错误情况
 * @param savedErrno 错误码，用于标识具体的错误类型
 */
void TcpConnection::handleError(int savedErrno)
{
    // 记录警告级别的日志信息
    logger->logMessage(Log::LogLevel::Warning,
        "TcpConnection socket error, fd=%d, errno=%d, reason=%s",  // 日志格式字符串
        socket_.getSocketFd(),    // 套接字文件描述符
        savedErrno,               // 错误码
        std::strerror(savedErrno));
}

/**
 * @brief 当TCP连接建立时调用的函数
 * 该函数在连接成功建立后被调用，用于处理连接建立后的相关操作
 */
void TcpConnection::connectEstablished()
{
    // 确保当前函数在IO线程中执行
    eventLoop_->assertInLoopThread();
    
    // 使用原子操作更新连接状态为已连接
    state_.store(State::Connected, std::memory_order_release);

    // 启动通道的读事件，开始接收数据
    channel_.enableReading();

    // 启动连接定时器，用于检测连接是否活跃
    startConnectionTimer();

    // 如果设置了连接回调函数，则调用该回调通知连接已建立
    if (connectionCallback_)
    {
        connectionCallback_(*this);
    }
}



/**
 * @brief 处理连接销毁
 * 
 * 该函数在TCP连接被销毁时调用，负责清理连接相关的资源。
 * 包括更新连接状态、禁用事件、移除Channel以及通知回调函数。
 * 
 * @note 该函数必须在事件循环线程中执行
 *       使用原子操作确保状态更新的线程安全
 *       连接状态必须从Connected或Disconnecting变为Disconnected
 */
void TcpConnection::connectDestroyed()
{
    // 确保在事件循环线程中执行
    eventLoop_->assertInLoopThread();

    // 检查并更新连接状态
    if (state_.load(std::memory_order_acquire) != State::Disconnected)
    {
        // 将状态更新为已断开
        state_.store(State::Disconnected, std::memory_order_release);
        // 禁用所有Channel事件
        channel_.disableAll();
    }

    // 从事件循环中移除Channel
    channel_.remove();

    // 通知连接回调函数
    if (connectionCallback_)
    {
        connectionCallback_(*this);
    }
}

void TcpConnection::shutdown()
{
    auto self = shared_from_this();

    eventLoop_->queueInLoop([self] {
        if (self->state_.load(std::memory_order_acquire) == State::Connected)
        {
            self->state_.store(State::Disconnecting, std::memory_order_release);
            self->shutdownInLoop();
        }
    });
}

void TcpConnection::shutdownInLoop()
{
    eventLoop_->assertInLoopThread();

    if (state_.load(std::memory_order_acquire) == State::Disconnected)
    {
        return;
    }

    if (!channel_.isWriting())
    {
        socket_.shutdownWrite();
    }
}

/**
 * 设置TcpConnection的上下文
 * @param context 要设置的上下文，使用std::any类型存储，可以容纳任意类型的数据
 */
void TcpConnection::setContext(std::any context)
{ 
    // 使用移动语义将传入的context赋值给成员变量context_
    context_ = std::move(context); 
}

std::any& TcpConnection::getContext()  
{ 
    return context_; 
}

/**
 * 启动连接定时器
 * 在事件循环中设置一个定时器，用于检测连接是否超时
 * 当超时时间到达后，将调用连接超时处理函数
 */
void TcpConnection::startConnectionTimer()
{
     // 确保在事件循环线程中执行
     eventLoop_->assertInLoopThread();

     // 设置一个定时器，超时时间由Timeout_指定
     // 使用lambda表达式捕获this指针，以便在定时器回调中访问TcpConnection对象的成员
     TimerId_ = eventLoop_->runAfter(Timeout_ , [this] {
        // 当定时器触发时，调用连接超时处理函数
        handleConnectionTimeout();
     });

}

/**
 * 刷新TCP连接的定时器
 * 当连接活动时，重置定时器以保持连接活跃状态
 * 确保在事件循环线程中执行此操作
 */
void TcpConnection::refreshConnectionTimer()
{
    // 确保当前在事件循环线程中执行
    eventLoop_->assertInLoopThread();

    // 如果定时器ID有效（即定时器已存在）
    if (TimerId_ != -1)
    {
        // 刷新定时器，重置超时时间
        eventLoop_->refreshTimer(TimerId_, Timeout_);
    }
}

/**
 * 取消TCP连接的定时器
 * 该函数用于取消与TCP连接关联的定时器，确保定时器不会触发不必要的回调
 * 注意：此函数必须在事件循环线程中调用
 */
void TcpConnection::cancelConnectionTimer()
{
    // 确保当前在事件循环线程中执行
    eventLoop_->assertInLoopThread();

    // 检查定时器ID是否有效（TimerId_ != -1表示定时器存在）
    if (TimerId_ != -1)
    {
        // 取消事件循环中的定时器
        eventLoop_->cancelTimer(TimerId_);
        // 将定时器ID重置为-1，表示定时器已取消
        TimerId_ = -1;
    }

}

/**
 * @brief 处理TCP连接超时的函数
 * 当连接超时时，根据当前连接状态执行相应操作
 */
void TcpConnection::handleConnectionTimeout()
{
    // 确保在事件循环线程中执行
    eventLoop_->assertInLoopThread();

    // 使用内存顺序获取方式读取连接状态
    State state = state_.load(std::memory_order_acquire);

    // 如果当前状态为已连接或正在断开连接
    if (state == State::Connected || state == State::Disconnecting)
    {
        // 记录连接超时的警告日志
        logger->logMessage(Log::LogLevel::Warning,
            "TcpConnection connection timeout, fd=%d",
            socket_.getSocketFd());

        // 处理连接关闭操作
        handleClose();
    }
}

/**
 * 启动组装计时器
 * 当请求到达时间为空值（初始化状态）时，才记录当前时间
 * 用于追踪请求的到达时间，可能用于超时检测或性能统计
 */
void TcpConnection::startAssembleTimer()
{
     if (requestArriveTime_ == std::chrono::steady_clock::time_point{})  // 失效值才打
        requestArriveTime_ = std::chrono::steady_clock::now();
}

/**
 * 清除组装计时器
 * 将请求到达时间重置为空的时间点
 */
void TcpConnection::clearAssembleTimer()
{
    // 将请求到达时间设置为默认构造的空时间点
    requestArriveTime_ = std::chrono::steady_clock::time_point{};
}

/**
 * 检查当前TCP连接是否拼包超时
 * @return 如果拼包超时返回true，否则返回false
 */
bool TcpConnection::isAssembleTimeout() const
{
     // 如果请求到达时间为空（即没有正在拼的批次），直接返回false
     if (requestArriveTime_ == std::chrono::steady_clock::time_point{})
        return false;  // 没有正在拼的批次，谈不上超时
    // 计算当前时间与请求到达时间的差值，判断是否超过设定的超时时间
    return std::chrono::steady_clock::now() - requestArriveTime_ > assembleTimeout;
}

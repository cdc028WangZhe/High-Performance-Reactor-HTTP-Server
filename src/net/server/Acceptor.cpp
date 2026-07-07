#include "reactornet/net/server/Acceptor.h"
#include "reactornet/net/reactor/EventLoop.h"
#include "reactornet/common/log.h"

#include <cerrno>
#include <cstring>
#include <unistd.h>
#include <utility>
#include <cstdlib>
#include <fcntl.h>

static constexpr int BackLog = 100;

/**
 * @brief Acceptor构造函数
 * 
 * 初始化连接接受器，创建监听socket并设置相关属性。
 * 使用RAII方式管理资源，确保资源正确初始化。
 * 
 * @param loop 事件循环指针
 * @param ip 要监听的IP地址
 * @param port 要监听的端口号
 * 
 * @note 构造函数必须在事件循环线程中执行
 *       使用/dev/null文件描述符防止文件描述符耗尽
 *       设置socket为非阻塞模式并启用端口复用
 */
Acceptor::Acceptor(EventLoop* loop, const std::string& ip, uint16_t port)
    : baseLoop_(loop),                           // 初始化事件循环指针
      listenSocket_(),                           // 创建监听socket
      acceptChannel_(loop, listenSocket_.getSocketFd()),  // 创建监听socket对应的Channel
      idleFd_(::open("/dev/null", O_RDONLY | O_CLOEXEC))  // 打开/dev/null文件描述符，防止文件描述符耗尽
{
    // 确保在事件循环线程中执行
    baseLoop_->assertInLoopThread();

    // 设置socket属性
    listenSocket_.setReusePort();      // 启用端口复用
    listenSocket_.setNonBlocking();     // 设置为非阻塞模式
    listenSocket_.setCloseOnExec();    // 设置在exec时关闭

    // 绑定地址并开始监听
    listenSocket_.Bind(ip, port);      // 绑定IP和端口
    listenSocket_.Listen(BackLog);     // 开始监听，设置连接队列长度

    // 设置Channel的读回调函数
    acceptChannel_.setReadCallback(
        [this]()  // 使用lambda表达式捕获this指针
        {
            // 当有新连接到达时，调用handleRead处理
            handleRead();
        });
}


Acceptor::~Acceptor() 
{
    baseLoop_->assertInLoopThread();

    acceptChannel_.disableAll();
    acceptChannel_.remove(); 
    
    ::close(idleFd_); 
}

/**
 * @brief 开始监听新连接
 * 
 * 该函数将监听socket设置为监听模式，并启用Channel的读事件。
 * 当有新连接到达时，会触发Channel的读事件，从而调用handleRead处理。
 * 
 * @note 该函数必须在事件循环线程中执行
 *       开始监听前必须设置新连接回调函数
 *       如果未设置回调函数，程序将终止
 */
void Acceptor::listen()
{
    // 确保在事件循环线程中执行
    baseLoop_->assertInLoopThread();

    // 检查是否设置了新连接回调函数
    if (!newConnectionCallback_)
    {
        // 如果未设置回调函数，记录致命错误日志并退出程序
        logger->logMessage(
            Log::LogLevel::Fatal,
            "Acceptor::listen(): new connection callback is not set");
        std::exit(1);
    }

    // 启用Channel的读事件监听
    // 当有新连接到达时，会触发读事件，调用handleRead
    acceptChannel_.enableReading();
}

/**
 * @brief 处理监听socket的可读事件
 * 
 * 当监听socket上有新连接到达时，此函数被调用。
 * 负责接受新连接并处理各种错误情况。
 * 
 * @note 该函数必须在事件循环线程中执行
 *       使用循环接受所有新连接，直到处理完所有可用连接
 *       处理了各种错误情况，包括文件描述符耗尽的情况
 */
void Acceptor::handleRead()
{
    // 确保在事件循环线程中执行
    baseLoop_->assertInLoopThread();

    // 循环接受所有新连接
    while (true)
    {
        int saved_errno = 0;
        // 接受新连接
        int connfd = listenSocket_.Accept(&saved_errno);

        // 成功接受新连接
        if (connfd >= 0)
        {
            // 如果设置了新连接回调函数，则调用它
            if (newConnectionCallback_)
            {
                newConnectionCallback_(connfd);
            }
            else
            {
                // 没有回调函数，关闭连接
                ::close(connfd);
            }
            // 继续接受下一个连接
            continue;
        }

        // 处理临时错误
        if (saved_errno == EAGAIN || saved_errno == EWOULDBLOCK)
        {
            // 没有更多连接可接受，退出循环
            break;
        }

        // 处理可重试的错误
        if (saved_errno == EINTR || saved_errno == ECONNABORTED)
        {
            // 被信号中断或连接被中止，继续尝试
            continue;
        }

        // 处理文件描述符耗尽的情况
        if (saved_errno == EMFILE || saved_errno == ENFILE) 
        {
            // 记录警告日志
            logger->logMessage(Log::LogLevel::Warning,
                 "accept: fd limit reached (errno=%d), skipping this round",
                 saved_errno);
            
            // 处理文件描述符耗尽的情况
            while (true) 
            {
                // 关闭空闲文件描述符
                ::close(idleFd_);
                // 尝试接受一个连接并立即关闭
                int fd = listenSocket_.Accept(&saved_errno);
                if (fd >= 0) 
                    ::close(fd); // 成功就关掉
                
                // 重新打开空闲文件描述符
                idleFd_ = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
                
                // 如果成功接受连接，继续处理
                if (fd >= 0)                          
                    continue;
                
                // 如果是信号中断，继续尝试
                if (saved_errno == EINTR)             
                    continue;
                
                // 其他错误，退出循环
                break;
            } 
            // 退出外层循环
            break;
        }

        // 处理其他错误
        handleError(saved_errno);
        break;
    }
}



/**
 * 处理Acceptor类中的错误情况
 * @param saved_errno 发生错误时保存的错误码
 */
void Acceptor::handleError(int saved_errno)
{
    // 记录致命级别的错误日志
    // 包含错误码和对应的错误信息
    logger->logMessage(Log::LogLevel::Fatal, 
        "Acceptor::handleRead() error: %d %s",
        saved_errno,strerror(saved_errno));

    // 退出程序，状态码为1表示异常终止
        std::exit(1);
}

void Acceptor::setNewConnectionCallback(NewConnectionCallback cb)
{
    newConnectionCallback_ = std::move(cb);
}
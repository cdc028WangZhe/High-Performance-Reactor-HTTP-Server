#include "reactornet/net/server/TcpServer.h"


#include <utility>

/**
 * @brief TCP服务器构造函数
 * 
 * 初始化TCP服务器，创建连接接受器和工作线程池。
 * 设置新连接的回调函数，用于处理新到达的连接。
 * 
 * @param ip 服务器绑定的IP地址
 * @param port 服务器监听的端口号
 * @param baseLoop 主事件循环指针
 * @param numThreads 工作线程数量，0表示单线程模式
 * 
 * @note 使用移动语义初始化IP地址字符串，避免不必要的拷贝
 *       Acceptor用于接受新连接
 *       EventLoopThreadPool用于处理IO事件
 */
TcpServer::TcpServer(std::string ip, uint16_t port, EventLoop* baseLoop, int numThreads)
    : baseLoop_(baseLoop),                    // 初始化主事件循环
      ip_(std::move(ip)),                      // 使用移动语义初始化IP地址
      port_(port),                            // 初始化端口号
      acceptor_(std::make_unique<Acceptor>(baseLoop_, ip_, port_)),  // 创建连接接受器
      threadPool_(std::make_unique<EventLoopThreadPool>(baseLoop_, numThreads))  // 创建线程池
{
    // 确保在事件循环线程中执行构造函数
    baseLoop_->assertInLoopThread();

    // 设置新连接的回调函数
    acceptor_->setNewConnectionCallback(
        [this](int connfd)  // 使用lambda表达式捕获this指针
        {
            // 当有新连接时，调用newConnection处理
            newConnection(connfd);
        });
}


TcpServer::~TcpServer()
{
     baseLoop_->assertInLoopThread();

}

/**
 * 启动TCP服务器
 * 该函数用于启动TCP服务器，包括启动线程池和开始监听连接
 */
void TcpServer::start()
{
    // 确保在事件循环线程中执行，保证线程安全
    baseLoop_->assertInLoopThread();

    // 启动线程池，为后续处理客户端连接做准备
    threadPool_->start();
    // 开始监听网络端口，接受新的客户端连接
    acceptor_->listen();
}

/**
 * TcpServer类的newConnection函数，处理新的客户端连接
 * @param connfd 新连接的文件描述符
 */
void TcpServer::newConnection(int connfd)
{
    // 确保在事件循环线程中执行
    baseLoop_->assertInLoopThread();

    // 从线程池中获取一个IO事件循环
    EventLoop* ioLoop = threadPool_->getNextLoop();

    // 创建一个新的TcpConnection对象共享指针
    auto connection =
        std::make_shared<TcpConnection>(ioLoop, connfd);

    // 将新连接保存到connections_映射中，以connfd为键
    connections_[connfd] = connection;

    // 设置消息回调函数，用于处理接收到的消息
    connection->setMessageCallback(messageCallback_);

    // 设置连接回调函数，用于处理连接建立事件
    connection->setConnectionCallback(connectionCallback_);
    
    // 设置写完成回调函数，用于处理数据发送完成事件
    connection->setWriteCompleteCallback(writeCompleteCallback_);
    
    // 设置关闭回调函数，当连接关闭时调用removeConnection方法
    connection->setCloseCallback(
        [this](TcpConnection& conn)
        {
            removeConnection(conn);
        });

    // 在IO事件循环中执行连接已建立的回调
    ioLoop->runInLoop(
        [connection]()
        {
            connection->connectEstablished();
        });
}
/**
 * 移除TCP连接的函数
 * @param connection 需要移除的TCP连接引用
 */
void TcpServer::removeConnection(TcpConnection& connection)
{
    // 获取当前连接的共享指针，确保在异步操作期间连接对象不会被销毁
    auto conn = connection.shared_from_this();

    // 在事件循环中执行移除连接的操作
    // 使用runInLoop确保在IO线程中安全执行
    baseLoop_->runInLoop(
        [this, conn]()  // 使用lambda表达式捕获this指针和连接的共享指针
        {
            removeConnectionInLoop(conn);  // 实际执行连接移除的函数
        });
}

/**
 * 在事件循环中移除TCP连接
 * @param connection 要移除的TCP连接指针
 */
void TcpServer::removeConnectionInLoop(
    const TcpConnectionPtr& connection)
{
    // 确保在IO线程中执行
    baseLoop_->assertInLoopThread();

    // 从连接映射中移除该连接
    connections_.erase(connection->getSocketFd());

    // 获取连接所属的事件循环
    EventLoop* ioLoop = connection->getLoop();

    // 将连接销毁操作加入队列，在IO线程中执行
    ioLoop->queueInLoop(
        [connection]()
        {
            // 调用连接的销毁方法
            connection->connectDestroyed();
        });
}

void TcpServer::setMessageCallback(MessageCallback callback)
{
    messageCallback_ = std::move(callback);
}

void TcpServer::setConnectionCallback(ConnectionCallback callback)
{
    connectionCallback_ = std::move(callback);
}

void TcpServer::setWriteCompleteCallback(WriteCompleteCallback callback)
{
    writeCompleteCallback_ = std::move(callback);
}
#include"reactornet/net/tcp/Socket.h"
#include "reactornet/common/log.h"

#include<sys/socket.h>
#include<netinet/in.h>
#include<arpa/inet.h>
#include<fcntl.h>
#include<unistd.h>
#include<sys/types.h>
#include<errno.h>
#include<string.h>
#include<cstdint>
#include<cstdlib>

Socket::Socket()
{
     socket_fd = ::socket(AF_INET, SOCK_STREAM, 0);
     if(socket_fd < 0)
     {
         logger->logMessage(Log::LogLevel::Fatal,"socket create failed : %d %s",errno, strerror(errno));
         exit(1);
     }
     logger->logMessage(Log::LogLevel::Debug,"socket create success");
}
Socket::~Socket()
{
     close();
}
Socket::Socket(int fd)
{
     socket_fd = fd;
}
void Socket::Bind(const std::string& ip, uint16_t port)
{
    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);

    if (ip == "0.0.0.0")
    {
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
    }
    else if (::inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1)
    {
        logger->logMessage(Log::LogLevel::Fatal, "invalid IPv4 address: %s", ip.c_str());
        std::exit(1);
    }

    if (::bind(socket_fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr)) < 0)
    {
        logger->logMessage(Log::LogLevel::Fatal,"bind failed: %d %s",errno,strerror(errno));

        std::exit(1);
    }

    logger->logMessage(Log::LogLevel::Debug, "bind success");
}

void Socket::Listen(int backlog)
{
     if(::listen(socket_fd, backlog) < 0)
     {
         logger->logMessage(Log::LogLevel::Fatal,"listen failed : %d %s",errno, strerror(errno));
         std::exit(1);
     }
     logger->logMessage(Log::LogLevel::Debug,"listen success");
    }

int Socket::Accept(int* saved_errno)
{
    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    socklen_t len = sizeof(addr);

    int connfd = ::accept(
        socket_fd,
        reinterpret_cast<sockaddr*>(&addr),
        &len);

    if (connfd < 0 && saved_errno != nullptr)
    {
        *saved_errno = errno;
    }

    return connfd;
}  

void Socket::close()
{
    if (socket_fd >= 0)
    {
        ::close(socket_fd);
        socket_fd = -1;
    }
}

int Socket::getSocketFd() const
{
    return socket_fd;
}

/**
 * @brief 设置socket为非阻塞模式
 * 
 * 该函数将socket文件描述符设置为非阻塞模式，使I/O操作不会阻塞当前线程。
 * 这是实现高性能网络编程的关键特性，常用于事件驱动模型。
 * 
 * @note 使用fcntl系统调用修改文件状态标志
 *       非阻塞模式下，I/O操作会立即返回
 *       如果操作无法立即完成，返回EAGAIN或EWOULDBLOCK错误
 * 
 * @warning 该函数必须在socket创建后立即调用
 *          非阻塞模式是高性能网络编程的基础
 */
void Socket::setNonBlocking()
{
    // 获取当前文件状态标志
    int flags = ::fcntl(socket_fd, F_GETFL, 0);
    
    // 检查获取标志是否成功
    if (flags < 0)
    {
        // 记录致命错误日志
        logger->logMessage(Log::LogLevel::Fatal, 
                          "setNonBlocking: fcntl(F_GETFL) failed... : %d %s", 
                          errno, 
                          strerror(errno));
        // 退出程序
        exit(1);
    }
    
    // 设置非阻塞标志
    if (fcntl(socket_fd, F_SETFL, flags | O_NONBLOCK) < 0)
    {
        // 记录致命错误日志
        logger->logMessage(Log::LogLevel::Fatal, 
                          "setNonBlocking: fcntl(F_SETFL) failed... : %d %s", 
                          errno, 
                          strerror(errno));
        // 退出程序
        exit(1);
    }
}


/**
 * @brief 设置文件描述符的执行时关闭标志
 * 
 * 该函数为socket文件描述符设置FD_CLOEXEC标志，确保在执行exec族函数时自动关闭该文件描述符。
 * 这是一个重要的安全措施，防止子进程意外继承父进程的文件描述符。
 * 
 * @note 使用fcntl系统调用设置标志
 *       如果设置失败，记录错误日志并退出程序
 *       FD_CLOEXEC标志是原子操作，不会影响其他文件描述符
 * 
 * @warning 该函数必须在socket创建后、exec族函数调用前调用
 *          否则可能导致文件描述符泄露
 */
void Socket::setCloseOnExec()
{
    // 获取当前文件描述符的标志
    int flags = ::fcntl(socket_fd, F_GETFD, 0);

    // 检查获取标志是否成功
    if (flags < 0)
    {
        // 记录致命错误日志
        logger->logMessage(
            Log::LogLevel::Fatal,
            "setCloseOnExec: fcntl(F_GETFD) failed: %d %s",
            errno,
            strerror(errno));

        // 退出程序
        std::exit(1);
    }

    // 设置FD_CLOEXEC标志
    if (::fcntl(socket_fd, F_SETFD, flags | FD_CLOEXEC) < 0)
    {
        // 记录致命错误日志
        logger->logMessage(
            Log::LogLevel::Fatal,
            "setCloseOnExec: fcntl(F_SETFD) failed: %d %s",
            errno,
            strerror(errno));

        // 退出程序
        std::exit(1);
    }
}


/**
 * 设置端口复用功能，允许多个套接字绑定到同一个端口
 * 这在需要创建多个相同服务的实例时非常有用，可以实现负载均衡
 */
void Socket::setReusePort()
{
    // 设置套接字选项的值，1表示启用端口复用
     int opt = 1;
    // 调用setsockopt设置套接字选项
    // 参数：套接字描述符、协议层、选项名称、选项值、选项值长度
     if(::setsockopt(socket_fd, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt)) < 0)
     {
        // 如果设置失败，记录致命错误日志
        // 包括错误码和错误信息
         logger->logMessage(Log::LogLevel::Fatal,"setsockopt failed : %d %s",errno,strerror(errno));
        // 退出程序，错误码为1
         exit(1);
     }
}

/**
 * 关闭套接字的写操作
 * 调用shutdown函数关闭socket的写半部分，即不再发送数据
 * 如果关闭失败，记录警告日志
 */
void Socket::shutdownWrite()
{
    // 调用系统shutdown函数关闭写操作，SHUT_WR表示关闭写半部分
    if (::shutdown(socket_fd, SHUT_WR) < 0)
    {
        // 记录警告日志，包含文件描述符、错误码和错误信息
        logger->logMessage(Log::LogLevel::Warning,
            "Socket shutdownWrite error, fd=%d, errno=%d, reason=%s",
            socket_fd,    // 套接字文件描述符
            errno,        // 错误码
            strerror(errno));
    }
}
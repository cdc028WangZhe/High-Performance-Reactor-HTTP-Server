#pragma once

#include <string>
#include <cstdint>

/**
 * @brief Socket类是对TCP套接字的封装
 * 
 * Socket类封装了TCP套接字的常用操作，包括创建、绑定、监听、接受连接等。
 * 它提供了更安全、更易用的接口，自动处理套接字的状态和错误检查。
 * 使用RAII（资源获取即初始化）的方式管理套接字资源，确保资源正确释放。
 */
class Socket 
{
public:
    /**
     * @brief 默认构造函数
     * 
     * 创建一个新的TCP套接字（AF_INET, SOCK_STREAM）
     */
    Socket();

    /**
     * @brief 带参数的构造函数
     * @param socket_fd 已存在的套接字文件描述符
     * 
     * 使用已创建的套接字文件描述符构造Socket对象
     */
    explicit Socket(int socket_fd);

    /**
     * @brief 析构函数
     * 
     * 自动关闭套接字，释放资源
     */
    ~Socket();

    // 禁用拷贝和移动操作
    Socket(const Socket&) = delete;            ///< 禁用拷贝构造
    Socket& operator=(const Socket&) = delete;  ///< 禁用拷贝赋值
    Socket(Socket&&) = delete;                 ///< 禁用移动构造
    Socket& operator=(Socket&&) = delete;      ///< 禁用移动赋值

    /**
     * @brief 获取套接字文件描述符
     * @return 套接字的文件描述符
     */
    int getSocketFd() const;

    /**
     * @brief 关闭套接字
     * 
     * 关闭套接字，释放相关资源
     */
    void close();

    /**
     * @brief 设置套接字为非阻塞模式
     * 
     * 将套接字设置为非阻塞模式，用于I/O多路复用
     */
    void setNonBlocking();

    /**
     * @brief 设置close-on-exec标志
     * 
     * 设置套接字的FD_CLOEXEC标志，确保在exec系列函数调用时自动关闭
     */
    void setCloseOnExec();

    /**
     * @brief 绑定地址和端口
     * @param ip 要绑定的IP地址
     * @param port 要绑定的端口号
     */
    void Bind(const std::string& ip, uint16_t port);

    /**
     * @brief 开始监听
     * @param backlog 最大连接队列长度
     */
    void Listen(int backlog);

    /**
     * @brief 接受新连接
     * @param savedErrno 用于保存错误码
     * @return 新连接的套接字文件描述符
     */
    int Accept(int* saved_errno);

    /**
     * @brief 设置端口重用
     * 
     * 设置SO_REUSEPORT选项，允许多个套接字绑定到相同的端口
     * 常用于实现负载均衡
     */
    void setReusePort();

    /**
     * @brief 关闭写端
     * 
     * 关闭套接字的写端，发送FIN信号
     * 用于优雅地关闭连接
     */
    void shutdownWrite();
    
private:
    int socket_fd;  ///< 套接字的文件描述符
};

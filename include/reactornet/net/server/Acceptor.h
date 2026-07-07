#pragma once

#include "reactornet/net/tcp/Socket.h"
#include "reactornet/net/reactor/Channel.h"

#include <cstdint>
#include <functional>
#include <string>

class EventLoop;

/**
 * @brief Acceptor类是TCP服务器的连接接受器
 * 
 * Acceptor负责监听指定IP和端口，接受新的客户端连接。
 * 当有新连接到达时，通过回调函数通知上层处理。
 * 它使用非阻塞I/O和事件驱动的方式，高效地处理连接请求。
 */
class Acceptor
{
public:
    /**
     * @brief 新连接回调函数类型
     * @param connfd 新连接的文件描述符
     * 
     * 当有新连接到达时，Acceptor会调用此回调函数，
     * 并将新连接的文件描述符作为参数传递
     */
    using NewConnectionCallback = std::function<void(int)>;

    /**
     * @brief 构造函数
     * @param baseLoop 主事件循环
     * @param ip 监听的IP地址
     * @param port 监听的端口号
     * 
     * 创建监听套接字，并设置非阻塞模式
     * 将监听套接字注册到事件循环中
     */
    Acceptor(EventLoop* baseLoop,
             const std::string& ip,
             uint16_t port);

    /**
     * @brief 析构函数
     * 
     * 关闭监听套接字，从事件循环中移除监听事件
     */
    ~Acceptor();

    // 禁用拷贝和移动操作
    Acceptor(const Acceptor&) = delete;            ///< 禁用拷贝构造
    Acceptor& operator=(const Acceptor&) = delete;  ///< 禁用拷贝赋值
    Acceptor(Acceptor&&) = delete;                 ///< 禁用移动构造
    Acceptor& operator=(Acceptor&&) = delete;      ///< 禁用移动赋值

    /**
     * @brief 设置新连接回调函数
     * @param callback 回调函数
     * 
     * 设置当有新连接到达时要调用的回调函数
     */
    void setNewConnectionCallback(NewConnectionCallback callback);

    /**
     * @brief 开始监听
     * 
     * 将监听套接字设置为监听模式，
     * 并在事件循环中注册可读事件
     */
    void listen();

private:
    /**
     * @brief 处理可读事件
     * 
     * 当监听套接字变为可读时，表明有新连接到达。
     * 接受新连接并调用回调函数通知上层。
     */
    void handleRead();
    
    /**
     * @brief 处理错误
     * @param saved_errno 错误码
     * 
     * 处理监听套接字上的错误情况
     */
    void handleError(int saved_errno);

private:
    EventLoop* baseLoop_;              ///< 主事件循环
    Socket listenSocket_;              ///< 监听套接字
    Channel acceptChannel_;           ///< 监听套接字对应的Channel
    NewConnectionCallback newConnectionCallback_; ///< 新连接回调函数
    int idleFd_;                      ///< 空闲文件描述符，用于处理EMFILE错误
};

#pragma once

#include"reactornet/net/tcp/TcpConnection.h"
#include"reactornet/net/reactor/EventLoopThreadPool.h"
#include"reactornet/net/reactor/EventLoop.h"
#include"reactornet/net/server/Acceptor.h"

#include <string>
#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>



using TcpConnectionPtr = std::shared_ptr<TcpConnection>;

/**
 * @brief TcpServer类是TCP服务器的实现
 * 
 * TcpServer实现了完整的TCP服务器功能，包括：
 * - 监听指定IP和端口
 * - 接受新连接
 * - 管理连接生命周期
 * - 处理网络I/O
 * - 使用线程池处理并发连接
 * 
 * 它采用Reactor模式，使用EventLoop作为事件循环的核心，
 * 通过Acceptor接受新连接，并将连接分发给工作线程处理。
 */
class TcpServer
{
public:
    /**
     * @brief 连接建立回调函数类型
     * @param connection TCP连接对象
     * 
     * 当新连接建立时调用，用于处理连接相关的逻辑
     */
    using ConnectionCallback = std::function<void(TcpConnection&)>;

    /**
     * @brief 数据写入完成回调函数类型
     * @param connection TCP连接对象
     * 
     * 当数据完全写入socket缓冲区时调用
     */
    using WriteCompleteCallback = std::function<void(TcpConnection&)>;

    /**
     * @brief 消息接收回调函数类型
     * @param conn TCP连接指针
     * @param inputBuffer 输入缓冲区指针
     * 
     * 当收到新消息时调用，参数包含连接对象和接收到的数据
     */
    using MessageCallback = std::function<void(const TcpConnectionPtr& conn, Buffer* inputBuffer)>;

private:
    /**
     * @brief 移除连接
     * @param connection 要移除的TCP连接对象
     * 
     * 从连接管理中移除指定的连接，并关闭socket
     */
    void removeConnection(TcpConnection& connection);
    
    /**
     * @brief 在事件循环中移除连接
     * @param connection 要移除的TCP连接指针
     * 
     * 在EventLoop线程中安全地移除连接
     */
    void removeConnectionInLoop(const TcpConnectionPtr& connection);
    
    /**
     * @brief 处理新连接
     * @param connfd 新连接的文件描述符
     * 
     * 当有新连接到达时，创建TcpConnection对象并初始化
     */
    void newConnection(int connfd);

private:
    EventLoop* baseLoop_;  ///< 主事件循环，用于接受新连接

    std::string ip_;      ///< 监听的IP地址
    uint16_t port_;       ///< 监听的端口号

    /**
     * @brief 连接管理容器
     * 存储所有活跃的TCP连接，使用文件描述符作为键
     * 注意：先声明，后析构，确保在析构时连接仍然有效
     */
    std::unordered_map<int, TcpConnectionPtr> connections_;

    /**
     * @brief 连接接受器
     * 负责监听和接受新连接
     */
    std::unique_ptr<Acceptor> acceptor_;

    /**
     * @brief 事件循环线程池
     * 用于处理I/O事件，提高并发性能
     * 注意：后声明，先析构，确保在析构时线程池仍在运行
     */
    std::unique_ptr<EventLoopThreadPool> threadPool_;

    MessageCallback messageCallback_;      ///< 消息接收回调
    ConnectionCallback connectionCallback_; ///< 连接建立回调
    WriteCompleteCallback writeCompleteCallback_; ///< 写完成回调

public:
    /**
     * @brief 构造函数
     * @param ip 监听的IP地址
     * @param port 监听的端口号
     * @param baseLoop 主事件循环
     * @param numThreads 工作线程数量，0表示单线程模式
     */
    TcpServer(std::string ip, uint16_t port, EventLoop* baseLoop, int numThreads = 0);

    /**
     * @brief 析构函数
     * 
     * 停止服务器，清理所有资源
     */
    ~TcpServer();

    // 禁用拷贝和移动操作
    TcpServer(const TcpServer&) = delete;            ///< 禁用拷贝构造
    TcpServer& operator=(const TcpServer&) = delete;  ///< 禁用拷贝赋值
    TcpServer(TcpServer&&) = delete;                 ///< 禁用移动构造
    TcpServer& operator=(TcpServer&&) = delete;      ///< 禁用移动赋值

    /**
     * @brief 启动服务器
     * 
     * 启动监听，开始接受新连接
     */
    void start();

    /**
     * @brief 设置消息接收回调函数
     * @param callback 回调函数
     */
    void setMessageCallback(MessageCallback callback);

    /**
     * @brief 设置连接建立回调函数
     * @param callback 回调函数
     */
    void setConnectionCallback(ConnectionCallback callback);

    /**
     * @brief 设置写完成回调函数
     * @param callback 回调函数
     */
    void setWriteCompleteCallback(WriteCompleteCallback callback);
};

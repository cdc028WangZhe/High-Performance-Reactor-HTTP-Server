#pragma once

#include"reactornet/net/reactor/Channel.h"
#include"reactornet/net/tcp/Buffer.h"
#include"reactornet/net/tcp/Socket.h"
#include "reactornet/net/reactor/EventLoop.h"

#include<functional>
#include <memory>
#include <string>
#include <atomic>
#include <any>
#include <chrono>

/**
 * @brief TcpConnection类表示一个TCP连接
 * 
 * TcpConnection封装了一个TCP连接的完整生命周期，包括：
 * - 连接的建立和关闭
 * - 数据的收发
 * - 事件处理
 * - 定时器管理
 * 
 * 它使用Channel类来管理文件描述符上的事件，
 * 使用Buffer类来处理数据的收发和缓冲。
 * 支持设置各种回调函数来处理连接事件。
 */
class TcpConnection : public std::enable_shared_from_this<TcpConnection>
{
private:
    /**
     * @brief 处理读事件
     * 
     * 当Channel可读时调用，从socket读取数据到inputBuffer_
     * 并调用messageCallback_处理接收到的数据
     */
    void handleRead();
    
    /**
     * @brief 处理写事件
     * 
     * 当Channel可写时调用，将outputBuffer_中的数据写入socket
     */
    void handleWrite();
    
    /**
     * @brief 处理连接关闭事件
     * 
     * 当连接正常关闭时调用，执行清理工作
     */
    void handleClose();
    
    /**
     * @brief 处理Channel错误
     * 
     * 当Channel发生错误时调用
     */
    void handleChannelError();
    
    /**
     * @brief 处理错误
     * @param savedErrno 错误码
     * 
     * 处理socket操作中的错误
     */
    void handleError(int saved_errno);

    /**
     * @brief 在事件循环中发送数据
     * @param message 要发送的消息
     * 
     * 将数据添加到outputBuffer_，并注册写事件
     */
    void sendInLoop(const std::string& message);

    /**
     * @brief 在事件循环中关闭连接
     * 
     * 优雅地关闭连接，确保所有数据都已发送
     */
    void shutdownInLoop();

    /**
     * @brief 启动连接定时器
     * 
     * 设置一个定时器，用于检测连接是否超时
     */
    void startConnectionTimer();
    
    /**
     * @brief 刷新连接定时器
     * 
     * 重置定时器，延长连接的生命周期
     */
    void refreshConnectionTimer();
    
    /**
     * @brief 取消连接定时器
     * 
     * 停止连接超时检测
     */
    void cancelConnectionTimer();
    
    /**
     * @brief 处理连接超时
     * 
     * 当连接超时时调用，关闭连接
     */
    void handleConnectionTimeout();

private:
    // 回调函数类型定义
    using MessageCallback = std::function<void(const std::shared_ptr<TcpConnection>&, Buffer* inbuffer)>;  ///< 消息接收回调
    using ConnectionCallback = std::function<void(TcpConnection&)>;                                     ///< 连接建立回调
    using WriteCompleteCallback = std::function<void(TcpConnection&)>;                                  ///< 写完成回调
    using CloseCallback = std::function<void(TcpConnection&)>;                                          ///< 连接关闭回调

    /**
     * @brief 连接状态枚举
     */
    enum class State
    {
        Connecting,    ///< 正在连接中
        Connected,     ///< 已连接
        Disconnecting, ///< 正在断开
        Disconnected   ///< 已断开
    };
    
    EventLoop* eventLoop_;            ///< 所属的事件循环
    Socket socket_;                   ///< 连接的socket
    Channel channel_;                 ///< socket对应的Channel

    Buffer inputBuffer_;              ///< 输入缓冲区
    Buffer outputBuffer_;             ///< 输出缓冲区

    std::any context_;                ///< 连接上下文
    std::atomic<State> state_;        ///< 连接状态

    MessageCallback messageCallback_;       ///< 消息接收回调
    ConnectionCallback connectionCallback_;  ///< 连接建立回调
    WriteCompleteCallback writeCompleteCallback_;  ///< 写完成回调
    CloseCallback closeCallback_;          ///< 连接关闭回调
    
    EventLoop::TimerId TimerId_ = -1;       ///< 定时器ID
    std::chrono::seconds Timeout_{60};      ///< 连接超时时间

    std::size_t maxInputBufferSize_ = 0;    ///< 最大输入缓冲区大小，0表示不限制

    std::chrono::steady_clock::time_point requestArriveTime_{};  ///< 请求到达时间
    
    static constexpr std::chrono::seconds assembleTimeout{8};    ///< 组装超时时间

public:
    /**
     * @brief 构造函数
     * @param loop 所属的事件循环
     * @param connfd 连接的文件描述符
     */
    TcpConnection(EventLoop* loop, int connfd);
    
    /**
     * @brief 析构函数
     */
    ~TcpConnection() = default;

    // 禁用拷贝和移动操作
    TcpConnection(const TcpConnection&) = delete;            ///< 禁用拷贝构造
    TcpConnection& operator=(const TcpConnection&) = delete;  ///< 禁用拷贝赋值
    TcpConnection(TcpConnection&&) = delete;                 ///< 禁用移动构造
    TcpConnection& operator=(TcpConnection&&) = delete;      ///< 禁用移动赋值

    /**
     * @brief 设置连接上下文
     * @param context 上下文数据
     */
    void setContext(std::any context);
    
    /**
     * @brief 获取连接上下文
     * @return 上下文数据的引用
     */
    std::any& getContext();
    
    /**
     * @brief 获取socket文件描述符
     * @return 文件描述符
     */
    int getSocketFd() const;

    /**
     * @brief 获取所属的事件循环
     * @return 事件循环指针
     */
    EventLoop* getLoop() const;
    
    /**
     * @brief 连接已建立
     * 
     * 当TCP连接建立后调用，设置连接状态为Connected
     */
    void connectEstablished();

    /**
     * @brief 连接已销毁
     * 
     * 当TCP连接断开后调用，执行清理工作
     */
    void connectDestroyed();

    /**
     * @brief 发送数据
     * @param message 要发送的消息
     * 
     * 将数据添加到输出缓冲区，并尝试发送
     */
    void send(const std::string& message);
    
    /**
     * @brief 关闭连接
     * 
     * 优雅地关闭连接，确保所有数据都已发送
     */
    void shutdown();
    
    /**
     * @brief 检查连接是否已建立
     * @return 如果连接已建立返回true，否则返回false
     */
    bool connected() const;
    
    /**
     * @brief 设置最大输入缓冲区大小
     * @param size 最大大小
     */
    void setMaxInputBufferSize(std::size_t size);

    /**
     * @brief 启动组装定时器
     * 
     * 用于检测数据组装是否超时
     */
    void startAssembleTimer();
    
    /**
     * @brief 清除组装定时器
     * 
     * 取消数据组装超时检测
     */
    void clearAssembleTimer();

    /**
     * @brief 检查是否组装超时
     * @return 如果超时返回true，否则返回false
     */
    bool isAssembleTimeout() const; 
    
    /**
     * @brief 设置消息接收回调
     * @param callback 回调函数
     */
    void setMessageCallback(MessageCallback callback);
    
    /**
     * @brief 设置连接建立回调
     * @param callback 回调函数
     */
    void setConnectionCallback(ConnectionCallback callback);
    
    /**
     * @brief 设置写完成回调
     * @param callback 回调函数
     */
    void setWriteCompleteCallback(WriteCompleteCallback callback);
    
    /**
     * @brief 设置连接关闭回调
     * @param callback 回调函数
     */
    void setCloseCallback(CloseCallback callback);
};

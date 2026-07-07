#pragma once


#include<cstdint>
#include<functional>

class EventLoop;

/**
 *  Channel类是对文件描述符(fd)及其相关事件的一种封装
 * 
 * Channel类用于管理文件描述符上的IO事件，与EventLoop配合使用，实现事件驱动编程。
 * 它通过回调函数机制，在特定事件发生时执行相应的处理函数。
 */
class Channel
{
private:
    /**
     * @brief 更新Channel的状态，通常用于更新fd上的事件
     */
    void update();

    // 回调函数类型定义
    using ReadCallback = std::function<void()>;    ///< 读事件回调函数类型
    using WriteCallback = std::function<void()>;   ///< 写事件回调函数类型
    using CloseCallback = std::function<void()>;   ///< 关闭事件回调函数类型
    using ErrorCallback = std::function<void()>;   ///< 错误事件回调函数类型

    uint32_t events;    ///< 我们感兴趣的事件（EPOLLIN, EPOLLOUT等）
    uint32_t revents;   ///< 实际发生的事件（由epoll返回）

    bool registered_;   ///< 标记Channel是否已注册到EventLoop中

    EventLoop* loop_;   ///< 所属的事件循环
    int fd_;           ///< 文件描述符

    // 各种事件的回调函数
    ReadCallback readCallback;      ///< 读事件回调
    WriteCallback writeCallback;    ///< 写事件回调
    CloseCallback closeCallback;    ///< 关闭事件回调
    ErrorCallback errorCallback;    ///< 错误事件回调

public:
    /**
     * 构造函数
     * loop 所属的事件循环
     * fd 要管理的文件描述符
     */
    Channel(EventLoop* loop, int fd);
    
    /**
     * 析构函数
     */
    ~Channel() = default;

    /**
     * 获取文件描述符
     * return 文件描述符
     */
    int getFd() const;
    
    /**
     * 获取我们感兴趣的事件
     * return 事件集合
     */
    uint32_t getEvents() const;
    
    /**
     * 设置实际发生的事件
     * revents 实际发生的事件
     */
    void setRevents(uint32_t revents);
    
    /**
     * 检查是否设置了写事件
     * 如果设置了写事件返回true，否则返回false
     */
    bool isWriting() const;
    
    /**
     * 检查Channel是否已注册到EventLoop中
     * 如果已注册返回true，否则返回false
     */
    bool  isRegistered() const;
    
    /**
     * 设置Channel的注册状态
     * registered 注册状态
     */
    void setRegistered(bool registered);
    
    /**
     * 从EventLoop中移除Channel
     */
    void remove();

    /**
     * 设置读事件回调函数
     * callback 读事件回调函数
     */
    void setReadCallback(ReadCallback callback);
    
    /**
     * 设置写事件回调函数
     * callback 写事件回调函数
     */
    void setWriteCallback(WriteCallback callback);
    
    /**
     * 设置关闭事件回调函数
     * callback 关闭事件回调函数
     */
    void setCloseCallback(CloseCallback callback);
    
    /**
     *  设置错误事件回调函数
     *  callback 错误事件回调函数
     */
    void setErrorCallback(ErrorCallback callback);

    /** 启用读事件监听*/
    void enableReading();
    
    /** 启用写事件监听*/
    void enableWriting();
    
    /**禁用读事件监听*/
    void disableReading();
    
    /** 禁用写事件监听*/
    void disableWriting();

    /**禁用所有事件监听*/
    void disableAll();

    /** 处理实际发生的事件
     * 根据revents的值调用相应的回调函数*/
    void handleEvent();
};

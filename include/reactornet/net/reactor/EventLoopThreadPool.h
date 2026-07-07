#pragma once

#include <memory>
#include <vector>
#include <cstddef>


class EventLoop;
class EventLoopThread;

/**
 * EventLoopThreadPool类是事件循环线程池的实现
 * 
 * EventLoopThreadPool管理一个由多个EventLoopThread对象组成的线程池，
 * 每个线程包含一个EventLoop对象，用于处理事件循环。
 * 这种设计可以充分利用多核CPU，提高并发处理能力。
 * 通常用于网络服务器中，将连接分散到不同的线程中处理。
 */
class EventLoopThreadPool
{
public:
    /**
     * 构造函数
     * baseLoop 主事件循环，通常用于接受新连接
     * numThreads 线程池中的线程数量
     */
    EventLoopThreadPool(EventLoop* baseLoop, int numThreads);

    /**
     * 析构函数
     * 
     * 停止所有线程并清理资源
     */
    ~EventLoopThreadPool();

    // 禁用拷贝和移动操作
    EventLoopThreadPool(const EventLoopThreadPool&) = delete;            ///< 禁用拷贝构造
    EventLoopThreadPool& operator=(const EventLoopThreadPool&) = delete;  ///< 禁用拷贝赋值
    EventLoopThreadPool(EventLoopThreadPool&&) = delete;                 ///< 禁用移动构造
    EventLoopThreadPool& operator=(EventLoopThreadPool&&) = delete;      ///< 禁用移动赋值

    /**
     * 启动线程池
     * 
     * 创建并启动所有工作线程，每个线程中运行一个EventLoop
     */
    void start();

    /**
     * 获取下一个可用的EventLoop
     * return EventLoop指针
     * 
     * 使用轮询算法从线程池中选择一个EventLoop返回
     * 通常用于将新连接分配到不同的线程中处理
     */
    EventLoop* getNextLoop();

private:
    int numThreads_;  ///< 线程池中的线程数量

    /**
     * 存储线程对象的容器
     * 使用unique_ptr管理EventLoopThread对象的生命周期
     */
    std::vector<std::unique_ptr<EventLoopThread>> threads_;

    /**
     * 存储每个线程对应的EventLoop指针的容器
     * 用于快速访问各个线程的EventLoop
     */
    std::vector<EventLoop*> loops_;

    std::size_t nextLoopIndex_;  ///< 用于轮询算法的索引，确保负载均衡

    /**
     * 基础事件循环
     * 通常用于接受新连接，然后将连接分发给工作线程处理
     */
    EventLoop* baseLoop_;
};

#pragma once

#include <condition_variable>
#include <mutex>
#include <thread>

class EventLoop;

/**
 * EventLoopThread类是运行EventLoop的线程封装
 * 
 * EventLoopThread创建一个线程，并在该线程中运行EventLoop。
 * 它提供了启动和停止事件循环的功能，是EventLoopThreadPool的基本单元。
 * 这种设计使得每个EventLoop运行在独立的线程中，实现线程隔离。
 */
class EventLoopThread
{
public:
    /**
     * 构造函数
     */
    EventLoopThread();

    /**
     * 析构函数
     * 
     * 如果线程正在运行，会等待线程退出
     */
    ~EventLoopThread();

    // 禁用拷贝和移动操作
    EventLoopThread(const EventLoopThread&) = delete;            ///< 禁用拷贝构造
    EventLoopThread& operator=(const EventLoopThread&) = delete;  ///< 禁用拷贝赋值
    EventLoopThread(EventLoopThread&&) = delete;                 ///< 禁用移动构造
    EventLoopThread& operator=(EventLoopThread&&) = delete;      ///< 禁用移动赋值

    /**
     * 启动事件循环线程
     * return 返回新创建的EventLoop指针
     * 
     * 创建一个新线程，在该线程中启动EventLoop，并返回EventLoop的指针
     * 调用者可以通过这个指针向EventLoop提交任务
     */
    EventLoop* startLoop();

private:
    /**
     * 线程主函数
     * 
     * 创建EventLoop并启动事件循环，直到收到退出信号
     */
    void threadFunc();

private:
    std::thread thread_;           ///< 线程对象
    EventLoop* loop_;              ///< EventLoop指针
    std::mutex mutex_;            ///< 互斥锁，保护条件变量
    std::condition_variable cond_; ///< 条件变量，用于同步
    bool started_;                ///< 标记线程是否已启动
};

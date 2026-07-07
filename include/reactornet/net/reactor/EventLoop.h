#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include <chrono>

class Channel;
class Poller;
class TimerWheel;

/**
 * EventLoop类是事件循环的核心实现
 * 
 * EventLoop采用事件驱动模型，在一个线程中运行事件循环，处理各种事件和任务。
 * 它集成了I/O多路复用、定时器任务、回调函数执行等功能，是整个网络库的核心组件。
 * EventLoop采用单线程模型，所有任务都在同一个线程中执行，避免了多线程同步问题。
 */
class EventLoop
{
public:
    using Functor = std::function<void()>;    ///< 任务函数类型
    using TimerId = int;                      ///< 定时器ID类型

    /**
     * 构造函数
     * 初始化事件循环的各种组件，包括Poller、定时器、唤醒机制等
     */
    EventLoop();
    
    /**
     * 析构函数
     * 停止事件循环，清理所有资源
     */
    ~EventLoop();

    // 禁用拷贝和移动操作，确保EventLoop的唯一性
    EventLoop(const EventLoop&) = delete;            ///< 禁用拷贝构造
    EventLoop& operator=(const EventLoop&) = delete;  ///< 禁用拷贝赋值
    EventLoop(EventLoop&&) = delete;                 ///< 禁用移动构造
    EventLoop& operator=(EventLoop&&) = delete;      ///< 禁用移动赋值

    /**
     * 启动事件循环
     * 
     * 进入事件循环，持续执行直到quit()被调用
     */
    void loop();
    
    /**
     * 退出事件循环
     * 
     * 设置running_为false，使loop()退出
     */
    void quit();

    /**
     * 在当前线程立即执行回调函数
     * callback 要执行的回调函数
     * 
     * 如果当前线程是EventLoop所在线程，立即执行回调函数
     * 否则，将回调函数加入队列，由事件循环后续执行
     */
    void runInLoop(Functor callback);
    
    /**
     * 将回调函数加入队列，由事件循环后续执行
     * callback 要执行的回调函数
     * 
     * 无论当前线程是否是EventLoop所在线程，都将回调函数加入队列
     * 由事件循环在合适的时机执行
     */
    void queueInLoop(Functor callback);

    /**
     *  更新Channel的状态
     *  channel 要更新的Channel对象
     * 
     * 将Channel的状态更新到Poller中，开始或停止监听相应事件
     */
    void updateChannel(Channel* channel);
    
    /**
     *  从事件循环中移除Channel
     *  channel 要移除的Channel对象
     * 
     * 从Poller中移除Channel，停止监听其事件
     */
    void removeChannel(Channel* channel);

    /**
     * 检查事件循环是否正在运行
     * return 如果事件循环正在运行返回true，否则返回false
     */
    bool isLooping() const;
    
    /**
     *检查当前线程是否是EventLoop所在线程
     * 如果是返回true，否则返回false
     * 
     * 用于确保线程安全，避免跨线程调用
     */
    bool isInLoopThread() const;
    
    /**
     * 断言当前线程是EventLoop所在线程
     * 如果当前线程不是EventLoop所在线程，会触发断言失败
     * 
     * 用于调试，确保关键操作在正确的线程中执行
     */
    void assertInLoopThread() const;

    /**
     * 添加一个延时任务
     * delay 延迟时间
     * callback 回调函数
     * return 定时器ID
     */
    TimerId runAfter(std::chrono::seconds delay, Functor callback);
    
    /**
     * 取消一个定时器
     * id 定时器ID
     */
    void cancelTimer(TimerId id);
    
    /**
     *  刷新定时器的延迟时间
     * id 定时器ID
     * delay 新的延迟时间
     */
    void refreshTimer(TimerId id, std::chrono::seconds delay);

private:
    /**
     * 唤醒事件循环
     * 
     * 当需要从其他线程向EventLoop发送任务时，通过写入wakeupFd来唤醒事件循环
     */
    void wakeup();
    
    /**
     * 处理唤醒事件
     * 
     * 读取wakeupFd上的数据，完成唤醒操作
     */
    void handleWakeupRead();
    
    /**
     * 处理定时器事件
     * 
     * 读取timerFd上的数据，并更新定时器轮
     */
    void handleTimerRead();
    
    /**
     * 执行待处理的任务
     * 
     * 执行所有在pendingFunctors_队列中的任务
     */
    void doPendingFunctors();

private:
    std::thread::id threadId_;  ///< EventLoop所在线程的ID

    std::atomic<bool> running_; ///< 事件循环运行状态标志

    std::vector<Channel*> activeChannels_;  ///< 活跃的Channel列表

    std::unique_ptr<Poller> poller_;  ///< I/O多路复用实现

    int wakeupFd_;  ///< 用于跨线程唤醒的文件描述符
    std::unique_ptr<Channel> wakeupChannel_;  ///< 唤醒Channel

    int timerFd_;  ///< 定时器文件描述符
    std::unique_ptr<Channel> timerChannel_;  ///< 定时器Channel
    std::unique_ptr<TimerWheel> timerWheel_; ///< 定时器轮实现

    std::chrono::steady_clock::time_point timerWheelTime_;  ///< 定时器轮更新时间

    std::mutex mutex_;  ///< 互斥锁，保护pendingFunctors_
    std::vector<Functor> pendingFunctors_;  ///< 待处理的任务队列
};

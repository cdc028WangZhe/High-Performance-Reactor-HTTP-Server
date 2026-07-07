#include "reactornet/net/reactor/EventLoopThread.h"
#include "reactornet/net/reactor/EventLoop.h"

EventLoopThread::EventLoopThread()
    : loop_(nullptr)
{
}

/**
 * EventLoopThread析构函数
 * 用于清理线程和事件循环资源
 */
EventLoopThread::~EventLoopThread()
{
    // 如果事件循环指针不为空
    if (loop_ != nullptr)
    {
        // 调用事件循环的quit方法，停止事件循环
        loop_->quit();
    }

    // 如果线程是可连接的（即尚未被连接）
    if (thread_.joinable())
    {
        // 等待线程结束，确保线程安全退出
        thread_.join();
    }
}

// EventLoopThread类的线程函数实现
void EventLoopThread::threadFunc()
{
    // 在线程中创建一个EventLoop实例
    EventLoop loop;

    // 使用互斥锁保护loop_的赋值操作，确保线程安全
    {
        std::lock_guard<std::mutex> lock(mutex_);
        loop_ = &loop;  // 将创建的EventLoop实例指针保存到成员变量中
    }

    // 通知其他线程，EventLoop已经创建完成
    cond_.notify_one();

    // 启动事件循环，开始处理IO事件
    loop.loop();
}

/**
 * 启动事件循环线程并返回事件循环指针
 * @return EventLoop* 指向新创建的事件循环对象的指针
 */
EventLoop* EventLoopThread::startLoop()
{
    // 创建并启动一个新的线程，执行threadFunc函数，this作为参数传递
    thread_ = std::thread(&EventLoopThread::threadFunc,this);

    // 使用互斥锁保护共享变量loop_
    std::unique_lock<std::mutex> lock(mutex_);

    // 等待条件变量，直到loop_被设置为非nullptr
    // 这是一个条件等待，确保线程已经启动并初始化了loop_
    cond_.wait(lock, [this]()
    {
        return loop_ != nullptr;
    });

    // 返回已初始化的事件循环指针
    return loop_;
}
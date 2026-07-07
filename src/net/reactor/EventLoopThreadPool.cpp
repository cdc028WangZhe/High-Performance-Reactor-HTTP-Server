#include"reactornet/net/reactor/EventLoopThreadPool.h"
#include"reactornet/net/reactor/EventLoopThread.h"
#include"reactornet/net/reactor/EventLoop.h"

EventLoopThreadPool::EventLoopThreadPool(EventLoop* baseLoop, int numThreads)
      :numThreads_(numThreads < 0 ? 0 : numThreads),
      nextLoopIndex_(0),
      baseLoop_(baseLoop)
{
    loops_.resize(numThreads_);
}

EventLoopThreadPool::~EventLoopThreadPool() = default;

/**
 * 获取下一个事件循环
 * @return 返回一个EventLoop指针，用于处理事件
 */
EventLoop* EventLoopThreadPool::getNextLoop()
{
    // 如果线程池为空，则返回基础循环
    if (threads_.empty())
    {
        return baseLoop_;
    }

    // 通过轮询方式获取下一个事件循环
    EventLoop* loop = loops_[nextLoopIndex_];

    // 更新下一个事件的索引，使用取模运算实现循环
    nextLoopIndex_ =
        (nextLoopIndex_ + 1) % threads_.size();

    // 返回获取到的事件循环
    return loop;
}

/**
 * 启动事件循环线程池
 * 创建指定数量的线程，并启动每个线程的事件循环
 */
void EventLoopThreadPool::start()
{
    // 根据线程数量调整线程池大小
    threads_.resize(numThreads_);
    // 循环创建并启动指定数量的线程
    for(std::size_t i = 0; i < static_cast<std::size_t>(numThreads_); ++i)
    {
        // 创建新的事件循环线程
        auto thread = std::make_unique<EventLoopThread>();
        // 启动线程的事件循环，并获取对应的EventLoop指针
        EventLoop* loop = thread->startLoop();
        // 将创建的线程添加到线程池
        threads_[i] = std::move(thread);
        // 将获取的事件循环指针保存到loops_数组中
        loops_[i] = loop;
    }
}
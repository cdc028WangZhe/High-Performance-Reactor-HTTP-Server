#include "reactornet/net/reactor/EventLoop.h"
#include "reactornet/net/reactor/Channel.h"
#include "reactornet/net/reactor/EpollPoller.h"
#include"reactornet/common/log.h"
#include "reactornet/net/timer/TimerWheel.h"

#include <sys/eventfd.h>
#include <unistd.h>
#include <sys/timerfd.h>

#include <cstdint>
#include <cstdlib>
#include <utility>
#include <cerrno>
#include <cstring>

EventLoop::EventLoop()
    : threadId_(std::this_thread::get_id()),
      running_(false),
      poller_(std::make_unique<EpollPoller>()),
      wakeupFd_(::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC)),
      timerFd_(-1)
{
    if (wakeupFd_ < 0)
       {
         int savedErrno = errno;

          logger->logMessage(
                           Log::LogLevel::Fatal,
                           "eventfd creation failed: errno=%d, error=%s",
                            savedErrno,
                            std::strerror(savedErrno));

          std::exit(1);
       }
    
    wakeupChannel_ =std::make_unique<Channel>(this, wakeupFd_);

    wakeupChannel_->setReadCallback(
        [this]()
        {
            this->handleWakeupRead();
        });

    wakeupChannel_->enableReading();

    timerWheel_ = std::make_unique<TimerWheel>();

timerFd_ = ::timerfd_create(CLOCK_MONOTONIC,TFD_NONBLOCK | TFD_CLOEXEC);

if (timerFd_ < 0)
{
    int savedErrno = errno;

    logger->logMessage(
        Log::LogLevel::Fatal,
        "timerfd_create failed: errno=%d, error=%s",
        savedErrno,
        std::strerror(savedErrno));

    std::exit(1);
}

timerChannel_ = std::make_unique<Channel>(this, timerFd_);

timerChannel_->setReadCallback(std::bind(&EventLoop::handleTimerRead, this));

itimerspec timerSpec{};
timerSpec.it_value.tv_sec = 1;
timerSpec.it_interval.tv_sec = 1;

timerWheelTime_ = std::chrono::steady_clock::now();

if (::timerfd_settime(timerFd_, 0 , &timerSpec , nullptr ) < 0)
{
    int savedErrno = errno;

    logger->logMessage(
        Log::LogLevel::Fatal,
        "timerfd_settime failed: errno=%d, error=%s",
        savedErrno,
        std::strerror(savedErrno));

    std::exit(1);
}

timerChannel_->enableReading();

}


EventLoop::~EventLoop()
{

    if (timerChannel_)
    {
        timerChannel_->remove();
        timerChannel_.reset();
    }

    if (timerFd_ >= 0)
    {
        ::close(timerFd_);
        timerFd_ = -1;
    }

    if (wakeupChannel_)
    {
        wakeupChannel_->remove();
        wakeupChannel_.reset();
    }

    if (wakeupFd_ >= 0)
    {
        ::close(wakeupFd_);
        wakeupFd_ = -1;
    }
}

void EventLoop::loop()
{
    running_.store(true, std::memory_order_relaxed);

     while (running_.load(std::memory_order_relaxed))
    {
       poller_->poll(-1, activeChannels_);

      for (Channel* activeChannel : activeChannels_)
      {
         activeChannel->handleEvent();
       }
       
       activeChannels_.clear();
       doPendingFunctors(); 
    }
}

void EventLoop::quit()
{
    running_.store(false, std::memory_order_relaxed);

    if (!isInLoopThread())
    {
        wakeup();
    }
}

bool EventLoop::isInLoopThread() const
{
    return threadId_ == std::this_thread::get_id();
}

void EventLoop::runInLoop(Functor cb)
{
    if(isInLoopThread())
    {
        cb();
    }
    else
    {
        queueInLoop(std::move(cb));
    }
}

void EventLoop::queueInLoop(Functor cb)
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pendingFunctors_.push_back(std::move(cb));
    }
    wakeup();
}

void EventLoop::wakeup()
{
    uint64_t one = 1;
    ssize_t n = ::write(wakeupFd_, &one, sizeof(one));

    if (n != static_cast<ssize_t>(sizeof(one)))
    {
        logger->logMessage(Log::LogLevel::Fatal,"EventLoop::wakeup() writes %zd bytes instead of 8", n);
        std::exit(1);          
    }
}

void EventLoop::doPendingFunctors()
{
    std::vector<Functor> functors;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        functors.swap(pendingFunctors_);
    }
    for(const Functor& functor : functors)
    {
        functor();
    }
}

void EventLoop::handleWakeupRead()
{
    uint64_t value = 0;
    ssize_t n = ::read(wakeupFd_, &value, sizeof(value));

    if (n != static_cast<ssize_t>(sizeof(value)))
    {
        logger->logMessage(Log::LogLevel::Fatal,"EventLoop::handleWakeupRead() reads %zd bytes instead of 8",n);
        std::exit(1);          
    }

}

void EventLoop::handleTimerRead()
{
    uint64_t expirations = 0;

    ssize_t n = ::read(timerFd_,&expirations,sizeof(expirations));

    if (n != static_cast<ssize_t>(sizeof(expirations)))
    {
        logger->logMessage(
            Log::LogLevel::Warning,
            "EventLoop::handleTimerRead() reads %zd bytes instead of 8",
            n);
        return;
    }

    for (uint64_t i = 0; i < expirations; ++i)
    {
        timerWheelTime_ += std::chrono::seconds(1);
        timerWheel_->tick(timerWheelTime_);
    }
}

/**
 * 更新通道的函数，根据通道的注册状态和事件类型执行不同的操作
 * @param channel 指向要更新的通道对象的指针
 */
void EventLoop::updateChannel(Channel* channel)
{
    // 检查通道是否已经注册
    if (channel->isRegistered())
    {
        // 如果已注册，则修改通道的事件
        poller_->modChannel(channel);
    }
    else
    {
        // 如果通道没有注册，检查是否有事件设置
        if (channel->getEvents() == 0)
        {
            // 如果没有事件，直接返回，不进行任何操作
            return;
        }

        // 如果有事件，则添加通道到轮询器中，并标记为已注册
        poller_->addChannel(channel);
        channel->setRegistered(true);
    }
}

/**
 * 从事件循环中移除一个通道
 * @param channel 要移除的通道指针
 */
void EventLoop::removeChannel(Channel* channel)
{
    // 检查通道是否已注册
    if(channel->isRegistered())
    {
        // 从轮询器中移除该通道
        poller_->delChannel(channel);
        // 更新通道的注册状态为未注册
        channel->setRegistered(false);
    }

}

/**
 * @brief 获取事件循环当前是否正在运行的状态
 * @return 如果事件循环正在运行则返回true，否则返回false
 * @note 使用std::memory_order_relaxed内存序进行原子操作，确保高效读取
 */
bool EventLoop::isLooping() const
{
    return running_.load(std::memory_order_relaxed);
}

void EventLoop::assertInLoopThread() const
{
    if (!isInLoopThread())
    {
        logger->logMessage(
            Log::LogLevel::Fatal,
            "EventLoop::assertInLoopThread() is not in loop thread");
        std::exit(1);
    }
}

EventLoop::TimerId EventLoop::runAfter(std::chrono::seconds delay, Functor callback)
{
    assertInLoopThread();
    return timerWheel_->addTimer(std::move(callback), delay);
}

/**
 * 取消指定定时器
 * @param timerId 要取消的定时器ID
 * @note 此函数必须在EventLoop所在的线程中调用
 */
void EventLoop::cancelTimer(TimerId timerId)
{
    // 确保在EventLoop所在的线程中执行
    assertInLoopThread();
    // 从时间轮中移除指定定时器
    timerWheel_->removeTimer(timerId);
}

/**
 * @brief 刷新定时器的超时时间
 * 
 * 该函数用于更新已存在定时器的超时时间。
 * 定时器将按照新的延迟时间重新安排执行。
 * 
 * @param timerId 要刷新的定时器ID
 * @param delay 新的延迟时间（秒）
 * 
 * @note 该函数必须在事件循环的线程中调用
 *       通过assertInLoopThread()确保线程安全
 *       实际刷新操作委托给TimerWheel对象完成
 */
void EventLoop::refreshTimer(TimerId timerId, std::chrono::seconds delay)
{
    // 确保在事件循环的线程中执行
    assertInLoopThread();
    
    // 委托给TimerWheel对象执行实际的刷新操作
    timerWheel_->refreshTimer(timerId, delay);
}

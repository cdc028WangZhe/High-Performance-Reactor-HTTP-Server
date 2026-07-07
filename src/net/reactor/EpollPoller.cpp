#include "reactornet/net/reactor/EpollPoller.h"
#include "reactornet/net/reactor/Channel.h"
#include "reactornet/common/log.h"

#include <sys/epoll.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <cstdlib>

/**
 * EpollPoller类的构造函数，用于创建epoll实例并初始化epoll文件描述符
 */
EpollPoller::EpollPoller()
{
    // 创建epoll实例，并设置EPOLL_CLOEXEC标志，确保在调用exec时文件描述符不会泄露给新程序
    epollfd_ = ::epoll_create1(EPOLL_CLOEXEC);

    // 检查epoll_create1是否成功创建
    if(epollfd_ < 0)
    {
       // 如果创建失败，记录致命级别的错误日志，包含错误码和错误信息
       logger->logMessage(Log::LogLevel::Fatal,"epoll_create1 failed: errno=%d, error=%s",errno,std::strerror(errno));
       // 退出程序，状态码为1表示异常退出
       std::exit(1);
    }
    // 如果创建成功，记录调试级别的日志，表示EpollPoller对象已成功创建
    logger->logMessage(Log::LogLevel::Debug,"EpollPoller created");
}

EpollPoller::~EpollPoller()
{
    ::close(epollfd_);
    logger->logMessage(Log::LogLevel::Debug,"EpollPoller destroyed");
}

/**
 * @brief 等待并处理IO事件
 * 
 * 该函数使用epoll_wait等待文件描述符上的IO事件，
 * 将活跃的Channel添加到activeChannels列表中。
 * 
 * @param timeout 等待超时时间（毫秒），-1表示无限等待
 * @param activeChannels 活跃的Channel列表（输出参数）
 * 
 * @note 错误处理：
 *       - 被信号中断(EINTR)时直接返回
 *       - 其他错误记录日志并退出程序
 * 
 * @note 日志记录：
 *       - 调试级别：记录实际获取的事件数量
 *       - 致命级别：记录epoll_wait失败信息
 */
void EpollPoller::poll(int timeout, ChannelList& activeChannels)
{
    // 定义最大事件数量
    constexpr int MaxEvents = 1024;
    // 创建epoll事件数组
    epoll_event events[MaxEvents]{};

    // 清空活跃Channel列表
    activeChannels.clear();

    // 调用epoll_wait等待事件
    int numEvents = ::epoll_wait(epollfd_, events, MaxEvents, timeout);

    // 处理epoll_wait的返回值
    if (numEvents < 0)
    {
        // 如果是被信号中断，直接返回
        if (errno == EINTR)
        {
            return;
        }

        // 其他错误，记录日志并退出
        logger->logMessage(Log::LogLevel::Fatal, "epoll_wait failed: errno=%d, error=%s", 
                         errno, std::strerror(errno));
        std::exit(1);
    }

    // 记录调试信息，显示实际获取的事件数量
    logger->logMessage(Log::LogLevel::Debug, "EpollPoller polled %d events", numEvents);

    // 处理所有活跃的事件
    for (int i = 0; i < numEvents; ++i)
    {
        // 从事件数据中获取Channel指针
        Channel* channel = static_cast<Channel*>(events[i].data.ptr);
        
        // 设置Channel的实际发生的事件
        channel->setRevents(events[i].events);
        
        // 将Channel添加到活跃列表中
        activeChannels.push_back(channel);
    }
}


/**
 * @brief 将Channel添加到epoll实例中
 * 
 * @param channel 要添加的Channel指针，包含文件描述符和事件信息
 */
void EpollPoller::addChannel(Channel* channel)
{
    // 初始化epoll_event结构体
    struct epoll_event event{};
    // 设置事件类型，从Channel获取
    event.events = channel->getEvents();
    // 将Channel指针存储在epoll_event的data.ptr中
    event.data.ptr = channel;
    // 执行epoll_ctl添加操作，将文件描述符和事件注册到epoll实例中
    int ret = ::epoll_ctl(epollfd_,EPOLL_CTL_ADD,channel->getFd(),&event);
    // 如果添加失败
    if(ret < 0)
    {
        // 记录致命错误日志，包含错误码和错误信息
        logger->logMessage(Log::LogLevel::Fatal,"epoll_ctl ADD failed : %d %s",errno,std::strerror(errno));
        // 退出程序
        std::exit(1);
    }
    // 记录调试信息，表示Channel已成功添加到epoll
    logger->logMessage(Log::LogLevel::Debug,"Channel added to epoll");
}

/**
 * 修改epoll事件监听描述符
 * @param channel 要修改的Channel对象指针
 */
void EpollPoller::modChannel(Channel* channel)
{
    // 初始化epoll_event结构体
    struct epoll_event event{};
    // 设置事件类型，从channel对象获取
    event.events = channel->getEvents();
    // 将channel指针存储在data.ptr中
    event.data.ptr = channel;
    // 调用epoll_ctl修改文件描述符对应的事件
    int ret = ::epoll_ctl(epollfd_,EPOLL_CTL_MOD,channel->getFd(),&event);
    // 如果修改失败
    if(ret < 0)
    {
        // 记录致命错误日志
        logger->logMessage(Log::LogLevel::Fatal,"epoll_ctl MOD failed : %d %s",errno,std::strerror(errno));
        // 退出程序
        std::exit(1);
    }
    // 记录调试信息日志
    logger->logMessage(Log::LogLevel::Debug,"Channel modified in epoll");
}

/**
 * 从epoll实例中删除一个Channel
 * @param channel 要删除的Channel指针
 */
void EpollPoller::delChannel(Channel* channel)
{
    // 调用epoll_ctl执行删除操作，参数为EPOLL_CTL_DEL
    int ret = ::epoll_ctl(epollfd_,EPOLL_CTL_DEL,channel->getFd(),nullptr);
    // 检查epoll_ctl返回值，如果小于0表示操作失败
    if(ret < 0)
    {
        // 记录致命错误日志，包含错误码和错误信息
        logger->logMessage(Log::LogLevel::Fatal,"epoll_ctl DEL failed : %d %s",errno,std::strerror(errno));
        // 退出程序
        std::exit(1);
    }
    logger->logMessage(Log::LogLevel::Debug,"Channel deleted from epoll");
}
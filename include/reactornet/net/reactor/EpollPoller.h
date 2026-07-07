#pragma once

#include "reactornet/net/reactor/Poller.h"

/**
 * EpollPoller类是基于Linux epoll实现的事件分发器
 * 
 * EpollPoller是Poller的具体实现之一，使用Linux的epoll系统调用来实现高效的多路复用I/O。
 * 它管理一组Channel对象，当文件描述符上有事件发生时，会通知相应的Channel处理事件。
 * Epoll相比select和poll有更好的性能，特别是在处理大量并发连接时。
 */
class EpollPoller : public Poller
{
public:
    /**
     * 构造函数
     * 初始化epoll实例
     */
    EpollPoller();

    /**
     *  析构函数
     * 关闭epoll实例
     */
    ~EpollPoller() override;

    // 禁用拷贝构造和赋值操作
    EpollPoller(const EpollPoller&) = delete;            ///< 禁用拷贝构造
    EpollPoller& operator=(const EpollPoller&) = delete;  ///< 禁用拷贝赋值
    EpollPoller(EpollPoller&&) = delete;                 ///< 禁用移动构造
    EpollPoller& operator=(EpollPoller&&) = delete;      ///< 禁用移动赋值

    /**
     * 等待事件发生
     * timeoutMs 超时时间（毫秒），-1表示无限等待
     * activeChannels 发生事件的Channel列表（输出参数）
     * 
     * 调用epoll_wait等待事件，并将活跃的Channel添加到activeChannels中
     */
    void poll(int timeoutMs, ChannelList& activeChannels) override;

    /**
     *  添加Channel到epoll实例
     *  channel 要添加的Channel对象
     * 
     * 将Channel对应的文件描述符添加到epoll实例中，并监听感兴趣的事件
     */
    void addChannel(Channel* channel) override;

    /**
     *  修改Channel在epoll实例中的监听事件
     *  channel 要修改的Channel对象
     * 
     * 更新Channel对应的文件描述符在epoll中的监听事件
     */
    void modChannel(Channel* channel) override;

    /**
     * 从epoll实例中删除Channel
     * channel： 要删除的Channel对象
     * 
     * 从epoll实例中移除Channel对应的文件描述符，停止监听其事件
     */
    void delChannel(Channel* channel) override;

private:
    int epollfd_;  ///< epoll实例的文件描述符
};

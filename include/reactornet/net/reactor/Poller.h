#pragma once

#include <vector>

class Channel;

/**
 * Poller类是I/O事件轮询器的抽象基类
 * 
 * Poller定义了事件轮询的接口，用于监控文件描述符上的I/O事件。
 * 它采用多路复用技术，同时监控多个文件描述符，当有事件发生时，
 * 通知相应的Channel进行处理。Poller是EpollPoller等具体实现类的基类。
 */
class Poller
{
public:
    /**
     * ChannelList类型定义
     * 用于存储活跃Channel的列表
     */
    using ChannelList = std::vector<Channel*>;

    /**
     *  构造函数
     */
    Poller() = default;

    /**
     * 虚析构函数
     * 确保派生类的析构函数能被正确调用
     */
    virtual ~Poller() = default;

    /**
     *  纯虚函数：等待事件发生
     * timeoutMs 超时时间（毫秒），-1表示无限等待
     * activeChannels 发生事件的Channel列表（输出参数）
     * 
     * 等待文件描述符上的事件发生，并将活跃的Channel添加到activeChannels中
     */
    virtual void poll(int timeoutMs, ChannelList& activeChannels) = 0;

    /**
     *  纯虚函数：添加Channel
     *  channel 要添加的Channel对象
     * 
     * 将Channel对应的文件描述符添加到轮询器中，开始监听其事件
     */
    virtual void addChannel(Channel* channel) = 0;

    /**
     *  纯虚函数：修改Channel
     *  channel 要修改的Channel对象
     * 
     * 更新Channel对应的文件描述符在轮询器中的监听事件
     */
    virtual void modChannel(Channel* channel) = 0;

    /**
     *  纯虚函数：删除Channel
     *  channel 要删除的Channel对象
     * 
     * 从轮询器中移除Channel对应的文件描述符，停止监听其事件
     */
    virtual void delChannel(Channel* channel) = 0;

    // 禁用拷贝和移动操作
    Poller(const Poller&) = delete;            ///< 禁用拷贝构造
    Poller& operator=(const Poller&) = delete;  ///< 禁用拷贝赋值
};

#include"reactornet/net/reactor/Channel.h"
#include "reactornet/net/reactor/EventLoop.h"

#include<sys/epoll.h>
#include<unistd.h>
#include <utility>

Channel::Channel(EventLoop* Loop, int fd)
:events(0)
,revents(0)
,registered_(false)
,loop_(Loop)
,fd_(fd)
{

}

int Channel::getFd() const
{
    return fd_;
}

uint32_t Channel::getEvents() const
{
     return events;
}

/**
 * 设置Channel对象的事件类型
 * @param ev 要设置的事件类型，使用uint32_t类型表示
 */
void Channel::setRevents(uint32_t ev)
{
    revents = ev;  // 将传入的事件类型赋值给Channel对象的revents成员变量
}

/**
 * 启用通道的可读事件
 * 该方法会将通道的事件设置为可读，并更新到epoll实例中
 */
void Channel::enableReading()
{
    // 使用位或操作将EPOLLIN(可读事件)、EPOLLRDHUP(TCP连接对端关闭事件)和EPOLLET(边缘触发模式)添加到当前事件中
    events |= (EPOLLIN | EPOLLRDHUP | EPOLLET);
    // 调用update方法将更新后的事件注册到epoll实例中
    update();
}

/**
 * 启用通道的可写状态
 * 当需要向连接写入数据时调用此函数
 * 它会将EPOLLOUT事件添加到通道的事件掩码中，并更新通道状态
 */
void Channel::enableWriting()
{
    // 使用位或操作将EPOLLOUT事件添加到当前事件集合中
    events |= EPOLLOUT;
    // 更新通道状态，使更改对事件循环生效
    update();
}

/**
 * 检查当前通道是否处于写入状态
 * @return 如果通道当前有写入事件发生则返回true，否则返回false
 */
bool Channel::isWriting() const
{
    // 通过按位与操作检查events中是否包含EPOLLOUT事件
    return events & EPOLLOUT;
}

void Channel::disableWriting()
{
    events &= ~EPOLLOUT;
    update();
}

void Channel::disableReading()
{
    events &= ~(EPOLLIN | EPOLLRDHUP);
    update();
}

void Channel::disableAll()
{
    events = 0;
    update();
}

/**
 * 更新通道状态的函数
 * 该函数将当前通道对象传递给事件循环的updateChannel方法进行处理
 * 这是通道与事件循环交互的重要接口
 */
void Channel::update()
{
    // 调用所属事件循环的updateChannel方法，并将当前通道对象作为参数传递
    loop_->updateChannel(this);
}

/**
 * @brief 处理文件描述符上的IO事件
 * 
 * 该函数根据epoll返回的事件集合，调用相应的回调函数处理IO事件。
 * 处理优先级：错误 > 关闭 > 读 > 写
 * 
 * @note 事件处理顺序很重要：
 *       1. 错误事件(EPOLLERR)优先处理
 *       2. 挂起事件(EPOLLHUP)在没有读事件时表示连接关闭
 *       3. 读事件(EPOLLIN)和对端关闭事件(EPOLLRDHUP)一起处理
 *       4. 写事件(EPOLLOUT)最后处理
 */
void Channel::handleEvent()
{
    // 处理错误事件
    if (revents & EPOLLERR)
    {
        // 如果设置了错误回调函数，则调用它
        if (errorCallback)
            errorCallback();
    }

    // 处理挂起事件（对端关闭）
    // 注意：当没有读事件时，EPOLLHUP表示连接已关闭
    if ((revents & EPOLLHUP) && !(revents & EPOLLIN))
    {
        // 如果设置了关闭回调函数，则调用它
        if (closeCallback)
            closeCallback();

        // 连接已关闭，直接返回，不再处理其他事件
        return;
    }

    // 处理读事件和对端关闭事件
    if (revents & (EPOLLIN | EPOLLRDHUP))
    {
        // 如果设置了读回调函数，则调用它
        if (readCallback)
            readCallback();
    }

    // 处理写事件
    if (revents & EPOLLOUT)
    {
        // 如果设置了写回调函数，则调用它
        if (writeCallback)
            writeCallback();
    }
}


/**
 * @brief 检查通道是否已注册
 * @return 返回通道的注册状态，true表示已注册，false表示未注册
 */
bool Channel::isRegistered() const
{
    return registered_;  // 返回通道的注册状态成员变量
}

/**
 * 设置通道的注册状态
 * @param registered 布尔值，表示通道是否注册
 */
void Channel::setRegistered(bool registered)
{
    registered_ = registered;  // 将传入的注册状态赋值给成员变量registered_
}

void Channel::setReadCallback(ReadCallback cb)
{
    readCallback = std::move(cb);
}

void Channel::setWriteCallback(WriteCallback cb)
{
    writeCallback = std::move(cb);
}

void Channel::setErrorCallback(ErrorCallback cb)
{
    errorCallback = std::move(cb);
}

void Channel::setCloseCallback(CloseCallback cb)
{
    closeCallback = std::move(cb);
}

/**
 * 从事件循环中移除当前通道
 * 该函数是Channel类的一个成员函数，用于将当前通道对象从所属的事件循环中移除
 * 这通常在通道不再需要监视任何事件时调用，可以防止不必要的事件通知
 */
void Channel::remove()
{
    loop_->removeChannel(this);  // 调用事件循环的removeChannel方法，传入当前通道对象的指针
}
#pragma once

#include <vector>
#include <cstddef>
#include <functional>
#include <chrono>
#include <unordered_map>

/**
 * @brief TimerWheelNode类是时间轮算法中的节点实现
 * 
 * TimerWheelNode表示时间轮中的一个定时器节点，包含：
 * - 定时器回调函数
 * - 定时器ID
 * - 过期时间
 * - 所在轮数
 * - 前后指针（用于双向链表）
 * 
 * 时间轮是一种高效管理定时器的数据结构，常用于服务器程序中
 * 处理超时事件，比传统定时器更节省资源。
 */
class TimerWheelNode
{
public:
    /**
     * @brief 定时器ID类型
     */
    using TimerId = int;
    
    /**
     * @brief 定时器回调函数类型
     * 当定时器到期时，会调用这个函数
     */
    using TimerCallback = std::function<void()>;

    /**
     * @brief 定时器回调函数
     * 定时器到期时执行的回调函数
     */
    TimerCallback callback;
    
    /**
     * @brief 定时器ID
     * 用于唯一标识一个定时器
     */
    TimerId id;
    
    /**
     * @brief 定时器过期时间点
     * 使用高精度时钟表示
     */
    std::chrono::steady_clock::time_point expireTime;
    
    /**
     * @brief 所在轮数
     * 表示定时器需要在时间轮转多少圈后触发
     */
    int round;
    
    /**
     * @brief 前驱节点指针
     * 用于双向链表操作
     */
    TimerWheelNode* prev;
    
    /**
     * @brief 后继节点指针
     * 用于双向链表操作
     */
    TimerWheelNode* next;

    /**
     * @brief 构造函数
     * @param id 定时器ID
     * @param callback 定时器回调函数
     * @param expireTime 过期时间点
     * @param round 所在轮数
     */
    TimerWheelNode(TimerId id, TimerCallback callback, std::chrono::steady_clock::time_point expireTime, int round);

    /**
     * @brief 析构函数
     * 使用默认实现
     */
    ~TimerWheelNode() = default;

    // 禁用拷贝和移动操作
    TimerWheelNode(const TimerWheelNode&) = delete;            ///< 禁用拷贝构造
    TimerWheelNode& operator=(const TimerWheelNode&) = delete;  ///< 禁用拷贝赋值
    TimerWheelNode(TimerWheelNode&&) = delete;                 ///< 禁用移动构造
    TimerWheelNode& operator=(TimerWheelNode&&) = delete;      ///< 禁用移动赋值
};

/**
 * @brief TimerList类是定时器链表实现
 * 
 * TimerList管理一个由TimerWheelNode节点组成的双向链表。
 * 使用哨兵节点（sentinel）简化边界条件处理，使链表操作更加统一。
 * 支持节点的插入、删除和清空操作，主要用于时间轮算法中的定时器管理。
 */
class TimerList
{
public:
    /**
     * @brief 构造函数
     * 
     * 初始化定时器链表，创建哨兵节点
     * 哨兵节点的prev和next都指向自己，形成空链表
     */
    TimerList();

    /**
     * @brief 析构函数
     * 
     * 清理定时器链表中的所有节点
     */
    ~TimerList();

    // 禁用拷贝和移动操作
    TimerList(const TimerList&) = delete;            ///< 禁用拷贝构造
    TimerList& operator=(const TimerList&) = delete;  ///< 禁用拷贝赋值
    TimerList(TimerList&&) = delete;                 ///< 禁用移动构造
    TimerList& operator=(TimerList&&) = delete;      ///< 禁用移动赋值

    /**
     * @brief 在链表头部插入节点
     * @param node 要插入的节点
     * 
     * 将新节点插入到链表的头部，成为新的第一个节点
     */
    void PushFront(TimerWheelNode* node);

    /**
     * @brief 从链表中移除节点
     * @param node 要移除的节点
     * 
     * 静态成员函数，可以从任何TimerList实例中移除节点
     * 更新节点的前后节点的指针，将节点从链表中分离
     */
    static void remove(TimerWheelNode* node);

    /**
     * @brief 清空链表
     * 
     * 移除链表中的所有节点（保留哨兵节点）
     */
    void clear();

    /**
     * @brief 哨兵节点
     * 
     * 哨兵节点是一个特殊的节点，它的prev和next指针指向自己
     * 用于简化边界条件处理，使链表操作更加统一
     */
    TimerWheelNode sentinel_;
};

/**
 * @brief TimerWheel类是时间轮算法的实现
 * 
 * TimerWheel是一种高效管理定时器的数据结构，采用分层时间轮设计。
 * 将时间划分为秒、分钟和小时三个层级，每个层级都是一个环形缓冲区。
 * 相比传统定时器，时间轮更节省资源，适合大量定时器场景。
 */
class TimerWheel
{
public:
    /**
     * @brief 定时器ID类型
     */
    using TimerId = int;
    
    /**
     * @brief 定时器回调函数类型
     * 当定时器到期时，会调用这个函数
     */
    using TimerCallback = std::function<void()>;

    /**
     * @brief 构造函数
     * 
     * 初始化时间轮的各个层级（秒、分钟、小时）
     * 初始化当前时间指针和下一个定时器ID
     */
    TimerWheel();

    /**
     * @brief 析构函数
     * 使用默认实现
     */
    ~TimerWheel() = default;

    // 禁用拷贝和移动操作
    TimerWheel(const TimerWheel&) = delete;            ///< 禁用拷贝构造
    TimerWheel& operator=(const TimerWheel&) = delete;  ///< 禁用拷贝赋值
    TimerWheel(TimerWheel&&) = delete;                 ///< 禁用移动构造
    TimerWheel& operator=(TimerWheel&&) = delete;      ///< 禁用移动赋值

    /**
     * @brief 添加定时器
     * @param callback 定时器回调函数
     * @param delay 延迟时间
     * @return 定时器ID
     * 
     * 根据延迟时间计算定时器应该插入的位置
     * 分配一个唯一的ID并返回
     */
    TimerId addTimer(TimerCallback callback, std::chrono::seconds delay);
    
    /**
     * @brief 移除定时器
     * @param id 要移除的定时器ID
     * 
     * 从时间轮和映射表中移除指定的定时器
     */
    void removeTimer(TimerId id);
    
    /**
     * @brief 时间轮前进
     * @param now 当前时间点
     * 
     * 更新时间轮的指针，检查是否有定时器到期
     * 将到期的定时器回调加入expiredCallbacks列表
     */
    void tick(std::chrono::steady_clock::time_point now);
    
    /**
     * @brief 刷新定时器
     * @param id 定时器ID
     * @param delay 新的延迟时间
     * 
     * 移除旧的定时器，添加一个新的定时器
     * 用于延长定时器的触发时间
     */
    void refreshTimer(TimerId id, std::chrono::seconds delay);

private:
    /**
     * @brief 插入定时器节点
     * @param node 要插入的节点
     * @param delay 延迟时间
     * 
     * 根据延迟时间计算节点应该插入的层级和位置
     */
    void insertNode(TimerWheelNode* node, std::chrono::seconds delay);
    
    /**
     * @brief 处理秒级槽位
     * @param secIndex 秒级槽位索引
     * @param now 当前时间点
     * @param expiredCallbacks 到期的回调函数列表（输出参数）
     * 
     * 处理指定秒级槽位中的所有定时器
     * 将到期的定时器回调加入expiredCallbacks
     */
    void processSecondSlot(int secIndex, std::chrono::steady_clock::time_point now, std::vector<TimerCallback>& expiredCallbacks);
    
    /**
     * @brief 处理分钟级槽位
     * @param minIndex 分钟级槽位索引
     * @param now 当前时间点
     * @param expiredCallbacks 到期的回调函数列表（输出参数）
     * 
     * 处理指定分钟级槽位中的所有定时器
     * 将到期的定时器回调加入expiredCallbacks
     */
    void processMinuteSlot(int minIndex, std::chrono::steady_clock::time_point now, std::vector<TimerCallback>& expiredCallbacks);
    
    /**
     * @brief 处理小时级槽位
     * @param hourIndex 小时级槽位索引
     * @param now 当前时间点
     * @param expiredCallbacks 到期的回调函数列表（输出参数）
     * 
     * 处理指定小时级槽位中的所有定时器
     * 将到期的定时器回调加入expiredCallbacks
     */
    void processHourSlot(int hourIndex, std::chrono::steady_clock::time_point now, std::vector<TimerCallback>& expiredCallbacks);

    /**
     * @brief 秒级槽位数组
     * 每个槽位是一个TimerList，存储该秒内到期的定时器
     */
    std::vector<TimerList> sec_slots;
    
    /**
     * @brief 分钟级槽位数组
     * 每个槽位是一个TimerList，存储该分钟内到期的定时器
     */
    std::vector<TimerList> min_slots;
    
    /**
     * @brief 小时级槽位数组
     * 每个槽位是一个TimerList，存储该小时内到期的定时器
     */
    std::vector<TimerList> hour_slots;

    /**
     * @brief 当前秒级指针
     * 指向当前时间在秒级槽位中的位置
     */
    int currentSec;
    
    /**
     * @brief 当前分钟级指针
     * 指向当前时间在分钟级槽位中的位置
     */
    int currentMin;
    
    /**
     * @brief 当前小时级指针
     * 指向当前时间在小时级槽位中的位置
     */
    int currentHour;
    
    /**
     * @brief 下一个定时器ID
     * 用于分配唯一的定时器标识
     */
    TimerId nextTimerId_;
    
    /**
     * @brief 定时器映射表
     * 存储定时器ID到节点的映射，便于快速查找和删除
     */
    std::unordered_map<TimerId, TimerWheelNode*> timers_map;
};


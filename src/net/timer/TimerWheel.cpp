#include"reactornet/net/timer/TimerWheel.h"

#include <utility>

TimerWheelNode::TimerWheelNode(
    TimerId id,
    TimerCallback callback,
    std::chrono::steady_clock::time_point expireTime,
    int round)
    : callback(std::move(callback)),
      id(id),
      expireTime(expireTime),
      round(round),
      prev(nullptr),
      next(nullptr)
{
}

TimerWheel::TimerWheel()
    : sec_slots(60),
      min_slots(60),
      hour_slots(24),
      currentSec(0),
      currentMin(0),
      currentHour(0),
      nextTimerId_(1)
{
}

TimerList::TimerList()
    : sentinel_(0, nullptr, std::chrono::steady_clock::now(), 0)
{
    sentinel_.next = &sentinel_;
    sentinel_.prev = &sentinel_;
}

TimerList::~TimerList()
{
    clear();
}


/**
 * 清空定时器链表
 * 遍历链表中的所有节点，逐个删除，并将哨兵节点的指针重置指向自身
 */
void TimerList::clear()
{
    // 从哨兵节点的下一个节点开始遍历
    TimerWheelNode* current = sentinel_.next;
    // 遍历链表，直到回到哨兵节点
    while (current != &sentinel_)
    {
        // 保存当前节点的下一个节点，防止删除后无法访问
        TimerWheelNode* nextNode = current->next;
        // 删除当前节点
        delete current;
        // 移动到下一个节点
        current = nextNode;
    }
    // 将哨兵节点的next指针指向自身
    sentinel_.next = &sentinel_;
    // 将哨兵节点的prev指针指向自身
    sentinel_.prev = &sentinel_;
}

// 将定时器节点添加到链表头部（前插操作）
void TimerList::PushFront(TimerWheelNode* node)
{
    // 设置新节点的next指向当前头节点的next
    node->next = sentinel_.next;
    // 设置新节点的prev指向哨兵节点
    node->prev = &sentinel_;
    // 将原头节点的prev指向新节点，完成双向连接
    sentinel_.next->prev = node;
    // 更新哨兵节点的next指向新节点，使新节点成为头节点
    sentinel_.next = node;
}

/**
 * 从定时器链表中移除指定的定时器节点
 * @param node 要移除的定时器节点指针
 */
void TimerList::remove(TimerWheelNode* node)
{
    // 检查节点指针是否有效，以及节点是否已在链表中（prev和next不为nullptr）
    if (node == nullptr || node->prev == nullptr || node->next == nullptr)
    {
        return;
    }
    
    // 将前一个节点的next指针指向当前节点的下一个节点
    // 将后一个节点的prev指针指向当前节点的前一个节点
    // 这样就从链表中断开了当前节点
    node->prev->next = node->next;
    node->next->prev = node->prev;

    // 重置当前节点的prev和next指针为nullptr
    // 表示该节点不再属于任何链表
    node->prev = nullptr;
    node->next = nullptr;
}

/**
 * @brief 将定时器节点插入到时间轮中
 * @param node 要插入的定时器节点
 * @param delay 延迟时间，以秒为单位
 */
void TimerWheel::insertNode(TimerWheelNode* node, std::chrono::seconds delay)
{
    // 获取延迟的总秒数
    auto totalSeconds = delay.count();

    // 如果延迟时间小于等于0，则设置为1秒
    if (totalSeconds <= 0)
    {
        totalSeconds = 1;
    }

    // 将秒数转换为无符号整型
    std::size_t seconds = static_cast<std::size_t>(totalSeconds);

    // 初始化节点的轮数为0
    node->round = 0;

    // 如果延迟时间小于60秒，插入到秒槽中
    if (seconds < 60)
    {
        // 计算秒槽的索引
        std::size_t slotIndex = (currentSec + seconds) % 60;
        // 将节点插入到对应秒槽的前面
        sec_slots[slotIndex].PushFront(node);
        return;
    }

    // 如果延迟时间小于3600秒（1小时），插入到分钟槽中
    if (seconds < 3600)
    {
        // 计算分钟偏移和秒偏移
        std::size_t minuteOffset = seconds / 60;
        std::size_t secondOffset = seconds % 60;

        // 计算秒进位
        std::size_t secondCarry = (currentSec + secondOffset) / 60;

        // 计算分钟槽的索引
        std::size_t slotIndex =
            (currentMin + minuteOffset + secondCarry) % 60;

        // 将节点插入到对应分钟槽的前面
        min_slots[slotIndex].PushFront(node);
        return;
    }

    // 如果延迟时间大于等于1小时，插入到小时槽中
    // 计算小时偏移、分钟偏移和秒偏移
    std::size_t hourOffset = seconds / 3600;
    std::size_t minuteOffset = (seconds % 3600) / 60;
    std::size_t secondOffset = seconds % 60;

    // 计算秒进位和分钟进位
    std::size_t secondCarry = (currentSec + secondOffset) / 60;
    std::size_t minuteCarry =
        (currentMin + minuteOffset + secondCarry) / 60;

    // 计算小时前进数和小时槽索引
    std::size_t hourAdvance = hourOffset + minuteCarry;
    std::size_t hourIndex = (currentHour + hourAdvance) % 24;

    // 计算节点需要经过的完整轮数
    node->round = static_cast<int>((hourAdvance - 1) / 24);

    // 将节点插入到对应小时槽的前面
    hour_slots[hourIndex].PushFront(node);
}

/**
 * @brief 添加定时器
 * 
 * 该函数向定时器轮中添加一个新的定时器，并返回定时器ID。
 * 定时器会在指定的延迟时间后执行回调函数。
 * 
 * @param callback 定时器到期时执行的回调函数
 * @param delay 定时器的延迟时间（秒）
 * @return 定时器ID，失败返回-1
 * 
 * @note 延迟时间必须大于0
 *       定时器ID从0开始递增
 *       定时器节点会被插入到适当的槽位中
 *       定时器ID和节点会被记录在映射表中
 */
TimerWheel::TimerId TimerWheel::addTimer(TimerCallback callback, std::chrono::seconds delay)
{
    // 计算总延迟秒数
    auto totalSeconds = delay.count();

    // 检查延迟时间是否有效
    if (totalSeconds <= 0)
    {
        return -1;  // 无效延迟时间，返回-1
    }

    // 生成新的定时器ID
    TimerId id = nextTimerId_++;

    // 计算过期时间
    auto expireTime = std::chrono::steady_clock::now() + delay;

    // 创建定时器节点
    TimerWheelNode* node =
        new TimerWheelNode(id, std::move(callback), expireTime, 0);

    // 将节点插入到定时器轮中
    insertNode(node, delay);

    // 记录定时器ID和节点的映射关系
    timers_map[id] = node;

    // 返回定时器ID
    return id;
}

void TimerWheel::removeTimer(TimerId id)
{
    auto it = timers_map.find(id);
    if (it == timers_map.end())
    {
        return;
    }

    TimerWheelNode* node = it->second;

    TimerList::remove(node);  // 从当前槽位摘除
    timers_map.erase(it);     // 删除索引
    delete node;              // 销毁唯一节点实例
}

/**
 * 时间轮的tick函数，用于推进时间轮并处理到期的定时器
 * @param now 当前时间点，用于判断定时器是否到期
 */
void TimerWheel::tick(std::chrono::steady_clock::time_point now)
{

    // 存储所有到期的定时器回调函数
    std::vector<TimerCallback> expiredCallbacks;

    // 秒针前进，并对60取模，实现循环
    currentSec = (currentSec + 1) % 60;

    // 如果秒针回到0，需要处理分钟槽位
    if (currentSec == 0)
    {
        // 分钟针前进，并对60取模，实现循环
        currentMin = (currentMin + 1) % 60;

        // 如果分钟针也回到0，需要处理小时槽位
        if (currentMin == 0)
        {
            // 小时针前进，并对24取模，实现循环
            currentHour = (currentHour + 1) % 24;
            // 处理小时槽位中到期的定时器
            processHourSlot(currentHour, now, expiredCallbacks);
        }

        // 处理分钟槽位中到期的定时器
        processMinuteSlot(currentMin, now, expiredCallbacks);
    }

    // 处理秒槽位中到期的定时器
    processSecondSlot(currentSec, now, expiredCallbacks);

    // 时间轮内部遍历、级联和删除全部完成后，
    // 再统一执行用户回调。
    for (auto& callback : expiredCallbacks)
    {
        if (callback)
        {
            callback();
        }
    }
}
   

void TimerWheel::processSecondSlot(int secIndex, std::chrono::steady_clock::time_point now
, std::vector<TimerCallback>& expiredCallbacks)
{
    TimerList& currentSlot = sec_slots[secIndex];
    TimerWheelNode* node = currentSlot.sentinel_.next;

    while (node != &currentSlot.sentinel_)
    {
        TimerWheelNode* nextNode = node->next;

        if (node->expireTime <= now)
        {
            TimerId id = node->id;
            auto callback = std::move(node->callback);

            TimerList::remove(node);
            timers_map.erase(id);
            delete node;

            expiredCallbacks.push_back(std::move(callback));
        }
        else
        {
            // 已到达该槽，但绝对时间还差不足一个 tick，
            // 移入下一秒槽，避免等完整一圈。
            TimerList::remove(node);

            std::size_t nextIndex =
                (currentSec + 1) % 60;

            sec_slots[nextIndex].PushFront(node);
        }

        node = nextNode;
    }
}

// 处理分钟轮中的某一个槽位。
// 当小时轮中的定时器下沉到分钟轮，或者分钟轮当前槽被推进到时，
// 这里会遍历该分钟槽中的所有定时器节点：
// 1. 如果定时器还没有真正到期，则继续下沉到秒级时间轮；
// 2. 如果定时器已经到期，则从时间轮和映射表中删除，并收集回调函数。
void TimerWheel::processMinuteSlot(int minIndex,
                                   std::chrono::steady_clock::time_point now,
                                   std::vector<TimerCallback>& expiredCallbacks)
{
    // 获取当前需要处理的分钟槽。
    TimerList& currentSlot = min_slots[minIndex];

    // 从哨兵节点的下一个节点开始遍历链表。
    TimerWheelNode* node = currentSlot.sentinel_.next;

    while (node != &currentSlot.sentinel_)
    {
        // 先保存下一个节点。
        // 因为当前节点后续可能会被移除、迁移甚至 delete，
        // 所以必须提前记录 next，避免链表结构变化后无法继续遍历。
        TimerWheelNode* nextNode = node->next;

        // 当前定时器还没有到期，需要从分钟轮下沉到秒轮。
        if (node->expireTime > now)
        {
            // 计算距离真正过期还剩多少秒。
            int secondsUntilExpire =
                std::chrono::duration_cast<std::chrono::seconds>(
                    node->expireTime - now).count();

            // 防御性处理：
            // 如果时间差被截断后小于等于 0，则至少放到下一秒槽，
            // 避免重新插入当前秒槽导致定时器处理异常。
            if (secondsUntilExpire <= 0)
            {
                secondsUntilExpire = 1;
            }

            // 根据当前秒指针和剩余秒数，计算应该下沉到秒轮中的哪个槽。
            std::size_t slotIndex =
                (currentSec + secondsUntilExpire) % 60;

            // 从分钟槽中摘除当前节点，然后插入对应秒槽。
            TimerList::remove(node);
            sec_slots[slotIndex].PushFront(node);
        }
        else
        {
            // 当前定时器已经到期，需要执行过期处理。
            TimerId id = node->id;

            // 将回调函数移动出来。
            // 后续节点会被 delete，所以回调必须在 delete 前取出。
            auto callback = std::move(node->callback);

            // 从当前分钟槽中移除节点，并从 id -> node 的映射表中删除。
            TimerList::remove(node);
            timers_map.erase(id);

            // 释放定时器节点。
            delete node;

            // 不在这里直接执行回调，而是先收集到 expiredCallbacks。
            // 这样可以避免在时间轮内部遍历链表时执行用户回调，
            // 降低回调中重新操作时间轮带来的复杂度。
            expiredCallbacks.push_back(std::move(callback));
        }

        // 继续处理原链表中的下一个节点。
        node = nextNode;
    }
}

// 处理小时轮中的某一个槽位。
// 小时轮用于管理更长时间范围的定时器。
// 当某个小时槽被推进到时，需要遍历该槽中的所有定时器节点：
// 1. 如果 round > 0，说明该定时器还需要等待若干轮小时轮循环；
// 2. 如果已经到期，则删除节点并收集回调；
// 3. 如果未到期但已经进入分钟级范围，则下沉到分钟轮。
void TimerWheel::processHourSlot(int hourIndex,
                                 std::chrono::steady_clock::time_point now,
                                 std::vector<TimerCallback>& expiredCallbacks)
{
    // 获取当前需要处理的小时槽。
    TimerList& currentSlot = hour_slots[hourIndex];

    // 从哨兵节点的下一个节点开始遍历链表。
    TimerWheelNode* node = currentSlot.sentinel_.next;

    while (node != &currentSlot.sentinel_)
    {
        // 提前保存下一个节点。
        // 当前节点可能会被删除或迁移到分钟轮，因此不能在操作后再访问 node->next。
        TimerWheelNode* nextNode = node->next;

        // round 表示该节点还需要等待多少轮小时轮循环。
        // 如果 round > 0，当前这次还不能下沉或触发，只需要减少轮数。
        if (node->round > 0)
        {
            --node->round;
        }
        // 如果 round 已经为 0，并且过期时间已经到达，则触发过期逻辑。
        else if (node->expireTime <= now)
        {
            TimerId id = node->id;

            // 回调需要在 delete 节点前移动出来。
            auto callback = std::move(node->callback);

            // 从小时槽链表中摘除，并从定时器映射表中删除。
            TimerList::remove(node);
            timers_map.erase(id);

            // 释放节点内存。
            delete node;

            // 将过期回调收集起来，交给外层统一执行。
            expiredCallbacks.push_back(std::move(callback));
        }
        else
        {
            // 定时器还没有到期，但已经不需要继续停留在小时轮中，
            // 可以根据剩余分钟数下沉到分钟轮。
            int minutesUntilExpire =
                std::chrono::duration_cast<std::chrono::minutes>(
                    node->expireTime - now).count();

            // 根据当前分钟指针和剩余分钟数，计算下沉到分钟轮的目标槽位。
            std::size_t slotIndex =
                (currentMin + minutesUntilExpire) % 60;

            // 从小时槽中摘除当前节点，插入到对应分钟槽。
            TimerList::remove(node);
            min_slots[slotIndex].PushFront(node);
        }

        // 继续处理原链表中的下一个节点。
        node = nextNode;
    }
}

// 刷新指定定时器的过期时间。
// 常用于连接活跃时刷新 idle timeout，例如连接有读写事件发生后，
// 将该连接对应的定时器重新延期。
// 
// 刷新流程：
// 1. 根据 TimerId 在 timers_map 中找到对应节点；
// 2. 从当前所在时间轮槽位中摘除；
// 3. 更新 expireTime 和 round；
// 4. 根据新的 delay 重新插入到秒轮、分钟轮或小时轮。
void TimerWheel::refreshTimer(TimerId id, std::chrono::seconds delay)
{
    // 查找定时器 id 是否存在。
    // 如果该定时器已经过期、被取消或不存在，则直接返回。
    auto it = timers_map.find(id);
    if (it == timers_map.end())
    {
        return;
    }

    // delay 必须是正数。
    // 非法延期时间不做刷新处理。
    auto totalSeconds = delay.count();
    if (totalSeconds <= 0)
    {
        return;
    }

    // 获取对应的定时器节点。
    TimerWheelNode* node = it->second;

    // 先从原来的时间轮槽位中摘除。
    // 后续会根据新的过期时间重新计算槽位并插入。
    TimerList::remove(node);

    // 更新新的过期时间。
    node->expireTime = std::chrono::steady_clock::now() + delay;

    // 刷新后重新计算所在层级，round 需要清零，
    // 具体是否需要设置 round 由 insertNode 根据 delay 决定。
    node->round = 0;

    // 按新的 delay 将节点重新插入到合适的时间轮槽位中。
    insertNode(node, delay);
}
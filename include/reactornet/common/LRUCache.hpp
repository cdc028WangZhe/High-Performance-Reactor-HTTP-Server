#pragma once

#include <cstddef>
#include <list>
#include <mutex>
#include <unordered_map>
#include <utility>

/**
 * @brief LRUCache类实现了LRU（最近最少使用）缓存算法
 * 
 * LRUCache使用双向链表和哈希表来实现高效的数据存取：
 * - 双向链表维护数据访问顺序
 * - 哈希表提供O(1)时间复杂度的查找
 * - 当缓存满时，淘汰最久未使用的数据
 * 
 * 该实现是线程安全的，使用互斥锁保护共享数据。
 */
template <typename K, typename V>
class LRUCache
{
public:
    /**
     * @brief 构造函数
     * @param capacity 缓存的最大容量
     * 
     * 初始化缓存，设置最大容量
     */
    explicit LRUCache(std::size_t capacity)
        : capacity_(capacity)
    {
    }

    /**
     * @brief 获取缓存中的值
     * @param key 要查找的键
     * @param value 用于存储找到的值
     * @return 如果找到返回true，否则返回false
     * 
     * 如果键存在，将其对应的节点移到链表头部（表示最近使用）
     * 并返回true，否则返回false
     */
    bool get(const K& key, V& value)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = map_.find(key);
        if (it == map_.end())
        {
            return false;
        }

        // 将访问的节点移到链表头部
        cache_.splice(cache_.begin(), cache_, it->second);
        value = it->second->second;
        return true;
    }

    /**
     * @brief 向缓存中添加或更新键值对
     * @param key 键
     * @param value 值
     * 
     * 如果键已存在，更新值并将节点移到链表头部
     * 如果键不存在，添加新节点到链表头部
     * 如果缓存已满，删除链表尾部的节点（最久未使用）
     */
    void put(const K& key, const V& value)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        auto it = map_.find(key);
        if (it != map_.end())
        {
            // 更新已存在的键值对
            it->second->second = value;
            cache_.splice(cache_.begin(), cache_, it->second);
            return;
        }

        // 添加新键值对到链表头部
        cache_.push_front(std::make_pair(key, value));
        map_[key] = cache_.begin();

        // 如果缓存已满，删除最久未使用的项
        if (cache_.size() > capacity_)
        {
            const K& oldKey = cache_.back().first;
            map_.erase(oldKey);
            cache_.pop_back();
        }
    }

    /**
     * @brief 获取当前缓存大小
     * @return 缓存中的元素数量
     */
    std::size_t size() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_.size();
    }

private:
    std::size_t capacity_;  ///< 缓存的最大容量
    
    /**
     * @brief 双向链表，维护数据访问顺序
     * 链表头部表示最近使用，尾部表示最久未使用
     */
    std::list<std::pair<K, V>> cache_;
    
    /**
     * @brief 哈希表，存储键到链表节点的映射
     * 提供O(1)时间复杂度的查找
     */
    std::unordered_map<K, typename std::list<std::pair<K, V>>::iterator> map_;
    
    /**
     * @brief 互斥锁，保证线程安全
     * mutable关键字允许在const成员函数中修改
     */
    mutable std::mutex mutex_;
};

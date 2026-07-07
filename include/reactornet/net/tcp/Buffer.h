#pragma once

#include<vector>
#include<cstddef>
#include <sys/types.h>

static constexpr size_t BUFFER_SIZE = 1024;

/**
 * @brief Buffer类是网络编程中的缓冲区实现
 * 
 * Buffer是一个高效的字节缓冲区，用于网络I/O中的数据收发。
 * 它采用环形缓冲区的设计，支持读写分离，避免数据拷贝。
 * 常用于TCP连接中的数据缓冲，实现数据的可靠传输。
 */
class Buffer 
{
public:
    /**
     * @brief 构造函数
     * 
     * 初始化缓冲区，read_offset和write_offset都设为0
     */
    Buffer();

    /**
     * @brief 析构函数
     * 
     * 使用默认实现，因为vector会自动管理内存
     */
    ~Buffer() = default;

    // 禁用拷贝和移动操作
    Buffer(const Buffer&) = delete;            ///< 禁用拷贝构造
    Buffer& operator=(const Buffer&) = delete;  ///< 禁用拷贝赋值
    Buffer(Buffer&&) = delete;                 ///< 禁用移动构造
    Buffer& operator=(Buffer&&) = delete;      ///< 禁用移动赋值

    /**
     * @brief 向缓冲区尾部添加数据
     * @param data 要添加的数据指针
     * @param size 数据大小
     * 
     * 将数据添加到缓冲区的可写部分
     * 如果空间不足，会自动扩容
     */
    void append(const char* data, size_t size);

    /**
     * @brief 获取可读数据大小
     * @return 可读数据的字节数
     */
    size_t readable() const;

    /**
     * @brief 获取可写空间大小
     * @return 可写空间的字节数
     */
    size_t writeable() const;

    /**
     * @brief 获取可读数据的起始位置
     * @return 可读数据的起始指针
     */
    const char* peek() const;

    /**
     * @brief 从缓冲区中提取数据
     * @param len 要提取的数据长度
     * 
     * 将read_offset前移len个字节，表示这些数据已被读取
     */
    void retrieve(size_t len);
    
    /**
     * @brief 从文件描述符读取数据
     * @param fd 文件描述符
     * @param savedErrno 用于保存错误码
     * @return 读取的字节数，-1表示错误
     * 
     * 从fd读取数据到缓冲区，直到缓冲区满或遇到EAGAIN
     */
    ssize_t readFd(int fd, int* savedErrno);
    
private:
    std::vector<char> buffer;  ///< 缓冲区存储，使用vector自动管理内存
    size_t read_offset;         ///< 读位置偏移
    size_t write_offset;        ///< 写位置偏移
};

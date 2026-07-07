#include"reactornet/net/tcp/Buffer.h"

#include<cstring>
#include<algorithm>
#include <sys/uio.h>
#include <cerrno>

Buffer::Buffer()
    : buffer(BUFFER_SIZE),
      read_offset(0),
      write_offset(0)
{
}

/**
 * @brief 向缓冲区尾部添加数据
 * 
 * 该函数将数据追加到缓冲区的尾部，处理空间不足的情况。
 * 采用智能的空间管理策略，优先移动数据而非立即扩容。
 * 
 * @param data 要添加的数据指针
 * @param len 数据的长度（字节数）
 * 
 * @note 空间不足时会智能处理：
 *       1. 如果总空间足够，移动已读数据释放空间
 *       2. 如果总空间不足，扩容缓冲区（至少两倍大小）
 *       使用memcpy确保高效的数据复制
 * 
 * @warning data指针必须有效，len必须正确
 *          避免添加空指针或零长度数据
 */
void Buffer::append(const char* data, size_t len)
{
    // 检查输入参数有效性
    if (data == nullptr || len == 0)
    {
        return;
    }
     
    // 检查是否有足够空间
    if (writeable() < len)
    {
        // 计算已读数据大小和总空间
        size_t readable_size = readable();
        size_t total_size = read_offset + writeable();
        
        // 情况1：总空间足够，但数据被分散
        if (total_size >= len)
        {
            // 将已读数据移动到缓冲区开头
            std::memmove(buffer.data(), buffer.data() + read_offset, readable_size);
            // 重置偏移量
            read_offset = 0;
            write_offset = readable_size;     
        }
        else
        {
            // 情况2：总空间不足，需要扩容
            // 新大小取当前大小两倍或所需空间中的较大值
            size_t newsize = std::max(write_offset + len, buffer.size() * 2);
            buffer.resize(newsize);
        }
    }
       
    // 将数据复制到缓冲区
    std::memcpy(buffer.data() + write_offset, data, len);
    // 更新写位置
    write_offset += len;
     
}


/**
 * @brief 从文件描述符读取数据到缓冲区
 * 
 * 该函数使用readv系统调用从文件描述符读取数据到缓冲区。
 * 采用分散读的方式，同时读取到内部缓冲区和额外缓冲区，
 * 提高读取效率，避免多次系统调用。
 * 
 * @param fd 文件描述符
 * @param savedErrno 用于保存错误码的指针
 * @return 成功返回读取的字节数，失败返回-1
 * 
 * @note 使用固定大小的额外缓冲区(65536字节)
 *       如果数据量超过内部缓冲区+额外缓冲区，超出部分会被丢弃
 *       读取的数据会追加到缓冲区尾部
 */
ssize_t Buffer::readFd(int fd, int* savedErrno)
{
    // 创建额外缓冲区，用于暂存内部缓冲区装不下的数据
    char extraBuffer[65536];
    // 创建iovec数组，用于分散读操作
    iovec vec[2];

    // 获取内部缓冲区的可写空间大小
    const size_t writable = writeable();

    // 设置第一个iovec：指向内部缓冲区的可写部分
    vec[0].iov_base = buffer.data() + write_offset;
    vec[0].iov_len = writable;

    // 设置第二个iovec：指向额外缓冲区
    vec[1].iov_base = extraBuffer;
    vec[1].iov_len = sizeof(extraBuffer);

    // 使用readv进行分散读，同时读取到两个缓冲区
    ssize_t n = ::readv(fd, vec, 2);

    // 处理读取结果
    if (n < 0)
    {
        // 读取失败，保存错误码
        if (savedErrno != nullptr)
        {
            *savedErrno = errno;
        }
        return -1;
    }

    // 计算实际读取的字节数
    const size_t bytesRead = static_cast<size_t>(n);

    // 判断读取的数据是否可以完全放入内部缓冲区
    if (bytesRead <= writable)
    {
        // 数据完全放入内部缓冲区，更新写位置
        write_offset += bytesRead;
    }
    else
    {
        // 内部缓冲区已满，先填满内部缓冲区
        write_offset = buffer.size();
        // 将剩余数据追加到缓冲区中
        append(extraBuffer, bytesRead - writable);
    }

    return n;
}

/**
 * 获取缓冲区中可读数据的字节数
 * @return 返回缓冲区中可读数据的字节数，即写入位置与读取位置之间的差值
 */
size_t Buffer::readable() const
{  // const成员函数，不会修改类的成员变量
    return write_offset - read_offset;  // 计算并返回可读数据的字节数
}

size_t Buffer::writeable() const
{
    return buffer.size() - write_offset;
}
const char* Buffer::peek() const
{
    return buffer.data() + read_offset;
}

void Buffer::retrieve(size_t len)
{
     if(len >= readable())
     {
          read_offset = 0;
          write_offset = 0;
     }else
     {
         read_offset += len;
     }
}



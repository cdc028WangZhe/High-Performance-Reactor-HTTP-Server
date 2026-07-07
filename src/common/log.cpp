#include"reactornet/common/log.h"

#include<iostream>
#include<string>
#include<time.h>
#include<unistd.h>
#include<stdarg.h>
#include<fcntl.h>
#include <cstdio>
#include <cstddef>
#include <cstdlib>
#include <cerrno>

namespace
{
constexpr std::size_t kBufferSize = 1024;
}

   /**
 * @brief Log类的构造函数，初始化日志系统
 * 
 * 根据指定的日志输出方式初始化相应的文件描述符。
 * 支持两种输出方式：
 * 1. 单文件输出：所有日志写入同一个文件
 * 2. 分类文件输出：不同级别的日志写入不同文件
 * 
 * @param method 日志输出方式（屏幕/单文件/分类文件）
 * @param minLevel 最小日志级别
 * @param logPath 日志文件路径（当method为File时使用）
 * @param logDir 日志目录路径（当method为ClassifiedFile时使用）
 */
Log::Log(LogMethod method, LogLevel minLevel, const std::string& logPath, const std::string& logDir)
    : method_(method)
    , minLevel_(minLevel)
    , fd_(-1)
    , debugFd_(-1)
    , infoFd_(-1)
    , warningFd_(-1)
    , fatalFd_(-1)
{
    // 如果是单文件输出模式
    if (method_ == LogMethod::File)
    {
        // 打开日志文件，使用追加模式
        fd_ = open(logPath.c_str(), O_CREAT | O_WRONLY | O_APPEND, 0644);
        if (fd_ < 0)
        {
            std::cerr << "open log.txt failed" << std::endl;
            std::exit(1);
        }
    }
    
    // 如果是分类文件输出模式
    if (method_ == LogMethod::ClassifiedFile)
    {
        // 确保目录路径以'/'结尾
        std::string dir = logDir;
        if (!dir.empty() && dir.back() != '/')
        {
            dir += '/';
        }
        
        // 为每个日志级别创建对应的日志文件
        // Debug级别日志文件
        debugFd_ = open((dir + "debug.txt").c_str(), O_CREAT | O_WRONLY | O_APPEND, 0644);
        if (debugFd_ < 0)
        {
            std::cerr << "open debug.txt failed" << std::endl;
            std::exit(1);
        }
        
        // Info级别日志文件
        infoFd_ = open((dir + "info.txt").c_str(), O_CREAT | O_WRONLY | O_APPEND, 0644);
        if (infoFd_ < 0)
        {
            std::cerr << "open info.txt failed" << std::endl;
            std::exit(1);
        }
        
        // Warning级别日志文件
        warningFd_ = open((dir + "warning.txt").c_str(), O_CREAT | O_WRONLY | O_APPEND, 0644);
        if (warningFd_ < 0)
        {
            std::cerr << "open warning.txt failed" << std::endl;
            std::exit(1);
        }
        
        // Fatal级别日志文件
        fatalFd_ = open((dir + "fatal.txt").c_str(), O_CREAT | O_WRONLY | O_APPEND, 0644);
        if (fatalFd_ < 0)
        {
            std::cerr << "open fatal.txt failed" << std::endl;
            std::exit(1);
        }
    }
}

   
   /**
 * @brief Log类的析构函数，清理日志系统资源
 * 
 * 析构函数负责关闭所有打开的日志文件描述符。
 * 根据日志输出方式的不同，可能需要关闭：
 * - 单个日志文件（File模式）
 * - 分类日志文件（ClassifiedFile模式）
 * 
 * 使用RAII（资源获取即初始化）原则，确保资源被正确释放。
 */
Log::~Log()
{
    // 如果打开了单文件模式的日志文件，则关闭它
    if (fd_ >= 0)
    {
        ::close(fd_);
    }

    // 如果打开了Debug级别的日志文件，则关闭它
    if (debugFd_ >= 0)
    {
        ::close(debugFd_);
    }

    // 如果打开了Info级别的日志文件，则关闭它
    if (infoFd_ >= 0)
    {
        ::close(infoFd_);
    }

    // 如果打开了Warning级别的日志文件，则关闭它
    if (warningFd_ >= 0)
    {
        ::close(warningFd_);
    }

    // 如果打开了Fatal级别的日志文件，则关闭它
    if (fatalFd_ >= 0)
    {
        ::close(fatalFd_);
    }
}

/**
 * @brief 记录日志消息
 * 
 * 根据指定的日志级别和格式记录日志消息。支持三种输出方式：
 * 1. 屏幕输出：直接输出到标准输出
 * 2. 单文件输出：写入到单个日志文件
 * 3. 分类文件输出：根据级别写入到不同文件
 * 
 * @param level 日志级别
 * @param format 格式字符串
 * @param ... 可变参数
 */
void Log::logMessage(LogLevel level, const char* format, ...)
{
    // 检查日志级别是否低于最小级别
    if (level < minLevel_)
    {
        return;
    }

    // 将日志级别转换为字符串
    const char* levelStr;
    switch (level)
    {
    case LogLevel::Info:
        levelStr = "Info";
        break;
    case LogLevel::Debug:
        levelStr = "Debug";
        break;
    case LogLevel::Warning:
        levelStr = "Warning";
        break;
    case LogLevel::Fatal:
        levelStr = "Fatal";
        break;
    default:
        levelStr = "Unknown";
        break;
    }

    // 获取当前时间并格式化
    char timeBuffer[kBufferSize];
    time_t now = time(NULL);
    struct tm localTime{};
    if (localtime_r(&now, &localTime) == nullptr)
    {
        return;
    }
    
    // 格式化时间字符串为 [YYYY-MM-DD HH:MM:SS]
    std::snprintf(timeBuffer, sizeof(timeBuffer), "[%04d-%02d-%02d %02d:%02d:%02d]",
                  localTime.tm_year + 1900,
                  localTime.tm_mon + 1,
                  localTime.tm_mday,
                  localTime.tm_hour,
                  localTime.tm_min,
                  localTime.tm_sec);
    
    // 处理可变参数，格式化消息内容
    char messageBuffer[kBufferSize];
    va_list arg;
    va_start(arg, format);
    vsnprintf(messageBuffer, kBufferSize, format, arg);
    va_end(arg);

    // 组合最终的日志格式：[级别][时间]消息
    char finalBuffer[2 * kBufferSize];
    std::size_t writeLength = 0;
    int len = snprintf(finalBuffer, sizeof(finalBuffer), "[%s]%s:%s\n", levelStr, timeBuffer, messageBuffer);
    
    // 处理可能的缓冲区溢出
    if (len < 0)
    {
        return;
    }
    else if (static_cast<std::size_t>(len) >= sizeof(finalBuffer))
    {
        writeLength = sizeof(finalBuffer) - 1;
    }
    else
    {
        writeLength = static_cast<std::size_t>(len);
    }

    // 根据日志输出方式写入不同的目标
    switch (method_)
    {
    case LogMethod::Screen:
    {
        // 输出到屏幕
        std::lock_guard<std::mutex> lock(screenMutex_);
        std::cout << finalBuffer;
        break;
    }
    case LogMethod::File:
    {
        // 写入到单个日志文件
        if (fd_ >= 0)
        {
            std::size_t written = 0;
            std::lock_guard<std::mutex> lock(fileMutex_);

            // 循环写入，直到所有数据写入或发生错误
            while (written < writeLength)
            {
                ssize_t n = ::write(fd_, finalBuffer + written, writeLength - written);
                if (n > 0)
                {
                    written += static_cast<std::size_t>(n);
                }
                else if (n < 0 && errno == EINTR)
                {
                    // 被信号中断，继续写入
                    continue;
                }
                else
                {
                    // 发生错误，退出循环
                    break;
                }
            }
        }
        break;
    }
    case LogMethod::ClassifiedFile:
    {
        // 根据级别写入到不同的日志文件
        int targetFd = -1;
        std::mutex* targetMutex = nullptr;

        switch (level)
        {
            case LogLevel::Debug:
                targetFd = debugFd_;
                targetMutex = &debugMutex_;
                break;
            case LogLevel::Info:
                targetFd = infoFd_;
                targetMutex = &infoMutex_;
                break;
            case LogLevel::Warning:
                targetFd = warningFd_;
                targetMutex = &warningMutex_;
                break;
            case LogLevel::Fatal:
                targetFd = fatalFd_;
                targetMutex = &fatalMutex_;
                break;
        }

        // 写入到对应的级别文件
        if (targetFd >= 0 && targetMutex != nullptr)
        {
            std::size_t written = 0;
            std::lock_guard<std::mutex> lock(*targetMutex);

            // 循环写入，直到所有数据写入或发生错误
            while (written < writeLength)
            {
                ssize_t n = ::write(targetFd, finalBuffer + written, writeLength - written);
                if (n > 0)
                {
                    written += static_cast<std::size_t>(n);
                }
                else if (n < 0 && errno == EINTR)
                {
                    // 被信号中断，继续写入
                    continue;
                }
                else
                {
                    // 发生错误，退出循环
                    break;
                }
            }
        }
        break;
    }
    }
}

   std::unique_ptr<Log> logger = nullptr;

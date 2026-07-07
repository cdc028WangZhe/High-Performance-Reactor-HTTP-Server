#pragma once

#include <mutex>
#include <memory>
#include <string>

/**
 * @brief Log类是日志系统的实现
 * 
 * Log类提供了线程安全的日志记录功能，支持多种日志级别和输出方式。
 * 可以输出到屏幕、文件或按级别分类存储到不同文件中。
 * 使用RAII模式管理文件资源，确保文件正确关闭。
 */
class Log
{
public:
    /**
     * @brief 日志级别枚举
     * 
     * Debug: 调试信息
     * Info: 一般信息
     * Warning: 警告信息
     * Fatal: 致命错误
     */
    enum class LogLevel
    {
        Debug = 0,    ///< 调试级别
        Info,         ///< 信息级别
        Warning,      ///< 警告级别
        Fatal         ///< 致命错误级别
    };

    /**
     * @brief 日志输出方式枚举
     * 
     * Screen: 输出到屏幕
     * File: 输出到单个文件
     * ClassifiedFile: 按级别分类输出到不同文件
     */
    enum class LogMethod
    {
        Screen,       ///< 输出到屏幕
        File,         ///< 输出到单个文件
        ClassifiedFile///< 按级别分类输出到不同文件
    };

    /**
     * @brief 构造函数
     * @param method 日志输出方式
     * @param minLevel 最小日志级别
     * @param logPath 日志文件路径（仅当method为File时有效）
     * @param logDir 日志目录路径（仅当method为ClassifiedFile时有效）
     */
    Log(LogMethod method,
        LogLevel minLevel,
        const std::string& logPath = "./log.txt",
        const std::string& logDir = ".");

    /**
     * @brief 析构函数
     * 
     * 关闭所有打开的日志文件
     */
    ~Log();

    // 禁用拷贝和移动操作
    Log(const Log&) = delete;            ///< 禁用拷贝构造
    Log& operator=(const Log&) = delete;  ///< 禁用拷贝赋值
    Log(Log&&) = delete;                 ///< 禁用移动构造
    Log& operator=(Log&&) = delete;      ///< 禁用移动赋值

    /**
     * @brief 记录日志消息
     * @param level 日志级别
     * @param format 格式字符串
     * @param ... 可变参数
     * 
     * 根据日志级别和输出方式记录日志
     * 使用可变参数支持格式化输出
     */
    void logMessage(LogLevel level, const char* format, ...);

private:
    LogMethod method_;            ///< 日志输出方式
    LogLevel minLevel_;           ///< 最小日志级别

    int fd_;                     ///< 普通日志文件描述符
    int debugFd_;                ///< Debug级别日志文件描述符
    int infoFd_;                 ///< Info级别日志文件描述符
    int warningFd_;              ///< Warning级别日志文件描述符
    int fatalFd_;                ///< Fatal级别日志文件描述符

    std::mutex screenMutex_;     ///< 屏幕输出互斥锁
    std::mutex fileMutex_;       ///< 普通文件互斥锁
    
    // 各级别日志文件的互斥锁
    std::mutex debugMutex_;      ///< Debug日志互斥锁
    std::mutex infoMutex_;       ///< Info日志互斥锁
    std::mutex warningMutex_;    ///< Warning日志互斥锁
    std::mutex fatalMutex_;      ///< Fatal日志互斥锁
};

extern std::unique_ptr<Log> logger;
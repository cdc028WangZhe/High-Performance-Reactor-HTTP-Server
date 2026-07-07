#include "reactornet/common/Daemon.h"

#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

namespace reactornet
{

/**
 * @brief 将当前进程转换为守护进程
 * 
 * 守护进程是运行在后台的进程，通常用于系统服务。
 * 该函数执行以下步骤：
 * 1. 创建新会话
 * 2. 改变工作目录
 * 3. 重定向标准输入输出错误
 * 4. 忽略特定信号
 * 
 * @param workDir 守护进程的工作目录
 * @param redirectPath 标准输入输出重定向到的文件路径
 * @return 成功返回true，失败返回false
 * 
 * 使用示例：
 * if (!daemonize("/var/run/myapp", "/var/log/myapp.log")) {
 *     // 处理错误
 * }
 */
bool daemonize(const std::string& workDir,
               const std::string& redirectPath)
{
    // 忽略子进程退出信号和挂断信号
    // 防止子进程成为僵尸进程
    signal(SIGCHLD, SIG_IGN);
    signal(SIGHUP, SIG_IGN);

    // 第一次fork：创建新进程，使父进程退出
    // 这确保子进程不是进程组组长，从而可以创建新会话
    pid_t pid = fork();
    if (pid < 0)
    {
        return false;
    }

    // 父进程退出，子进程继续执行
    if (pid > 0)
    {
        ::exit(0);
    }

    // 创建新会话，使进程成为会话组长
    // 这使得进程与终端脱离
    if (setsid() < 0)
    {
        return false;
    }

    // 改变工作目录到指定路径
    // 防止守护进程因为原目录被卸载而出错
    if (chdir(workDir.c_str()) < 0)
    {
        return false;
    }

    // 打开重定向文件
    // 使用O_APPEND确保日志追加写入
    int fd = open(redirectPath.c_str(),
                  O_RDWR | O_CREAT | O_APPEND,
                  0644);
    if (fd < 0)
    {
        return false;
    }

    // 重定向标准输入、输出和错误到文件
    // 防止守护进程意外输出到终端
    if (dup2(fd, STDIN_FILENO) < 0 ||
        dup2(fd, STDOUT_FILENO) < 0 ||
        dup2(fd, STDERR_FILENO) < 0)
    {
        if (fd > STDERR_FILENO)
        {
            close(fd);
        }
        return false;
    }

    // 关闭不再需要的文件描述符
    if (fd > STDERR_FILENO)
    {
        close(fd);
    }

    return true;
}


}
#include "reactornet/common/Daemon.h"
#include "reactornet/common/log.h"
#include "reactornet/http/HttpServer.h"
#include "reactornet/net/reactor/EventLoop.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <signal.h>
#include <string>
#include <unistd.h>

struct ServerConfig
{
    bool enableDaemon = false;

    std::string ip = "0.0.0.0";
    uint16_t port = 8080;
    int threads = 4;

    std::string documentRoot = "./wwwroot";

    Log::LogMethod logMethod = Log::LogMethod::File;
    Log::LogLevel logLevel = Log::LogLevel::Info;
    std::string logPath = "./log.txt";
    std::string logDir = ".";
};

static std::string toLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) {
                       return static_cast<char>(std::tolower(c));
                   });
    return s;
}

static bool parseLogLevel(const std::string& value, Log::LogLevel& level)
{
    std::string v = toLower(value);

    if (v == "debug")
    {
        level = Log::LogLevel::Debug;
        return true;
    }

    if (v == "info")
    {
        level = Log::LogLevel::Info;
        return true;
    }

    if (v == "warning" || v == "warn")
    {
        level = Log::LogLevel::Warning;
        return true;
    }

    if (v == "fatal")
    {
        level = Log::LogLevel::Fatal;
        return true;
    }

    return false;
}

static bool parseLogMethod(const std::string& value, Log::LogMethod& method)
{
    std::string v = toLower(value);

    if (v == "screen")
    {
        method = Log::LogMethod::Screen;
        return true;
    }

    if (v == "file")
    {
        method = Log::LogMethod::File;
        return true;
    }

    if (v == "classified")
    {
        method = Log::LogMethod::ClassifiedFile;
        return true;
    }

    return false;
}

static bool requireValue(int argc, char* argv[], int index)
{
    if (index + 1 >= argc)
    {
        std::cerr << "missing value for option: " << argv[index] << std::endl;
        return false;
    }

    return true;
}

static bool parseArgs(int argc, char* argv[], ServerConfig& config)
{
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];

        if (arg == "-d" || arg == "--daemon")
        {
            config.enableDaemon = true;
        }
        else if (arg == "--ip")
        {
            if (!requireValue(argc, argv, i)) return false;
            config.ip = argv[++i];
        }

        else if (arg == "--port")
        {
            if (!requireValue(argc, argv, i)) return false;

            int port = 0;
            try
            {
                port = std::stoi(argv[++i]);
            }
            catch (const std::exception&)
            {
                std::cerr << "invalid port (not a number): " << argv[i] << std::endl;
                return false;
            }

            if (port <= 0 || port > 65535)
            {
                std::cerr << "invalid port: " << port << std::endl;
                return false;
            }

            config.port = static_cast<uint16_t>(port);
        }
        else if (arg == "--threads")
        {
            if (!requireValue(argc, argv, i)) return false;

            int threads = 0;
            try
            {
                threads = std::stoi(argv[++i]);
            }
            catch (const std::exception&)
            {
                std::cerr << "invalid threads (not a number): " << argv[i] << std::endl;
                return false;
            }

            if (threads < 0)
            {
                std::cerr << "invalid threads: " << threads << std::endl;
                return false;
            }

            config.threads = threads;
        }
        else if (arg == "--root")
        {
            if (!requireValue(argc, argv, i)) return false;
            config.documentRoot = argv[++i];
        }
        else if (arg == "--log")
        {
            if (!requireValue(argc, argv, i)) return false;
            config.logPath = argv[++i];
        }
        else if (arg == "--level")
        {
            if (!requireValue(argc, argv, i)) return false;

            if (!parseLogLevel(argv[++i], config.logLevel))
            {
                std::cerr << "invalid log level: " << argv[i] << std::endl;
                return false;
            }
        }
        else if (arg == "--log-method")
        {
            if (!requireValue(argc, argv, i)) return false;

            if (!parseLogMethod(argv[++i], config.logMethod))
            {
                std::cerr << "invalid log method: " << argv[i] << std::endl;
                return false;
            }
        }
        else if (arg == "--log-dir")
        {
            if (!requireValue(argc, argv, i)) return false;
            config.logDir = argv[++i];
        }
        else
        {
            std::cerr << "unknown option: " << arg << std::endl;
            return false;
        }
    }

    return true;
}

int main(int argc, char* argv[])
{
    ::signal(SIGPIPE, SIG_IGN);

    ServerConfig config;

    if (!parseArgs(argc, argv, config))
    {
        return 1;
    }

    config.documentRoot =
        std::filesystem::absolute(config.documentRoot).lexically_normal().string();

    config.logPath =
        std::filesystem::absolute(config.logPath).lexically_normal().string();

    config.logDir =
        std::filesystem::absolute(config.logDir).lexically_normal().string();

    if (!std::filesystem::exists(config.documentRoot) ||
        !std::filesystem::is_directory(config.documentRoot))
    {
        std::cerr << "invalid document root: "
                  << config.documentRoot << std::endl;
        return 1;
    }

    if (config.enableDaemon)
    {
        if (!reactornet::daemonize("/", "/dev/null"))
        {
            return 1;
        }
    }

    logger = std::make_unique<Log>(config.logMethod,
                                   config.logLevel,
                                   config.logPath,
                                   config.logDir);

    logger->logMessage(Log::LogLevel::Info,
                       "server start, ip=%s, port=%d, threads=%d, root=%s",
                       config.ip.c_str(),
                       config.port,
                       config.threads,
                       config.documentRoot.c_str());

    EventLoop loop;

    HttpServer server(&loop,
                      config.ip,
                      config.port,
                      config.threads,
                      config.documentRoot);

    server.start();
    loop.loop();

    return 0;
}
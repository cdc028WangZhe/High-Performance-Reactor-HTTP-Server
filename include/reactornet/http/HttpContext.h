#pragma once

#include "reactornet/http/HttpRequest.h"

#include <cstddef>

#include <string_view>

class Buffer;

class HttpContext
{
    public:

    // 最大请求头大小限制：16 KB。防止恶意客户端发送超大头部耗尽服务器内存
    static constexpr std::size_t kMaxHeaderSize = 16 * 1024;
    
    // 最大请求体大小限制：4 MB。防止恶意客户端上传超大文件耗尽服务器内存
    static constexpr std::size_t kMaxBodySize = 4 * 1024 * 1024;
    
    // 底层 TCP 接收缓冲区的最大容量限制：头部 + 请求体
    static constexpr std::size_t kMaxInputBufferSize = kMaxHeaderSize + kMaxBodySize;

    // HTTP 请求解析状态机状态
    enum class ParseState
    {
      // 正在解析请求行和请求头
      PARSE_REQUEST_LINE_AND_HEADERS,
      // 请求行和头部已解析完毕，正在解析请求体
      PARSE_BODY
    };
    
    // HTTP 请求解析结果
    enum class ParseResult
    {
     PARSE_OK,    // 解析完成，成功获得一个完整的 HTTP 请求
     PARSE_ERROR, // 解析失败（如格式错误、非法字符、超出长度限制等）
     PARSE_AGAIN  // 数据不完整，需要等待 TCP 连接上的更多数据到达才能继续解析
    };

    // 默认构造函数，内部应将状态初始化为 PARSE_REQUEST_LINE_AND_HEADERS
    HttpContext();
    
    // 默认析构函数
    ~HttpContext() = default;

    // 核心解析函数：尝试从 TCP 接收缓冲区中解析出 HTTP 请求
    // inputBuffer: 底层 TCP 连接的输入缓冲区
    // 返回值: 解析结果（PARSE_OK, PARSE_ERROR, PARSE_AGAIN）
    ParseResult parseRequest(Buffer* inputBuffer);
    
    // 获取解析得到的 HttpRequest 对象的只读引用
    // 只有在 parseRequest 返回 PARSE_OK 后调用此函数才有意义
    const HttpRequest& getRequest() const;

    // 重置上下文状态，用于 TCP 连接的复用（Keep-Alive 长连接）
    // 当处理完一个请求后，调用此函数清空旧数据，准备解析下一个请求
    void reset();

    private:
    
    // 解析单行 HTTP 请求行（例如："GET /index.html HTTP/1.1\r\n"）
    // input: 请求行的字符串视图
    // 返回值: 解析是否成功
    bool parseRequestLine(std::string_view input);

    // 解析单行 HTTP 请求头（例如："Content-Type: text/html\r\n"）
    // input: 头部行的字符串视图
    // 返回值: 解析是否成功
    bool parseHeaderLine(std::string_view input);
    
    // 解析请求行和所有请求头（循环查找 \r\n 并调用上述两个函数，直到遇到空行 \r\n\r\n）
    // input: 包含请求行和头部的字符串视图
    // 返回值: 解析是否成功
    bool parseRequestLineAndHeaders(std::string_view input);
    
    private:
    
    // 当前解析状态机的状态，记录解析进度
    ParseState state_;
    
    // 存储解析结果的 HTTP 请求对象，包含 method, path, version, headers, body 等字段
    HttpRequest request_;
};
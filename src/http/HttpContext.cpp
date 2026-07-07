#include "reactornet/http/HttpContext.h"
#include "reactornet/http/HttpRequest.h"
#include "reactornet/net/tcp/Buffer.h"

#include <string_view>

HttpContext::HttpContext() 
:state_(HttpContext::ParseState::PARSE_REQUEST_LINE_AND_HEADERS)
{
    
}

const HttpRequest& HttpContext::getRequest() const 
{
    return request_;
}

/**
 * 重置HTTP上下文对象的状态和请求对象
 * 将状态重置为初始状态，并重置请求对象
 */
void HttpContext::reset()
{
    // 将解析状态重置为解析请求行和头部的初始状态
    state_ = HttpContext::ParseState::PARSE_REQUEST_LINE_AND_HEADERS;
    // 重置请求对象，清除所有已解析的数据
    request_.reset();
}

/**
 * @brief 解析HTTP请求行
 * 
 * 该函数解析HTTP请求的第一行，格式为：METHOD PATH VERSION
 * 例如："GET /index.html HTTP/1.1"
 * 
 * 解析流程：
 * 1. 提取请求方法（METHOD）
 * 2. 提取请求路径（PATH）
 * 3. 提取HTTP版本（VERSION）
 * 
 * @param requestLine HTTP请求行的字符串视图
 * @return 解析成功返回true，失败返回false
 * 
 * @note HTTP请求行的格式必须为：METHOD PATH VERSION
 *       各部分之间用空格分隔
 *       METHOD、PATH和VERSION都不能为空
 */
bool HttpContext::parseRequestLine(std::string_view requestLine)
{
    // 查找第一个空格，分隔请求方法和路径
    std::size_t firstSpace = requestLine.find(' ');

    // 如果没有找到空格，格式错误
    if (firstSpace == std::string_view::npos)
    {
        return false;
    }

    // 提取请求方法（第一个空格之前的部分）
    std::string_view method = requestLine.substr(0, firstSpace);

    // 跳过方法后面的空格
    std::size_t pos = firstSpace + 1;
    while (pos < requestLine.size() && requestLine[pos] == ' ')
    {
        ++pos;
    }

    // 查找第二个空格，分隔路径和版本
    std::size_t secondSpace = requestLine.find(' ', pos);

    // 如果没有找到第二个空格，格式错误
    if (secondSpace == std::string_view::npos)
    {
        return false;
    }

    // 提取请求路径（两个空格之间的部分）
    std::string_view path = requestLine.substr(pos, secondSpace - pos);

    // 跳过路径后面的空格
    std::size_t versionPos = secondSpace + 1;
    while (versionPos < requestLine.size() && requestLine[versionPos] == ' ')
    {
        ++versionPos;
    }

    // 提取HTTP版本（最后一个空格之后的部分）
    std::string_view version = requestLine.substr(versionPos);

    // 检查三个部分都不能为空
    if (method.empty() || path.empty() || version.empty())
    {
        return false;
    }

    // 设置请求方法
    if (!request_.setMethod(method))
    {
        return false;
    }
    
    // 设置请求路径
    request_.setPath(path);

    // 设置HTTP版本
    if (!request_.setVersion(version))
    {
        return false;
    }

    return true;
}


/**
 * @brief 解析HTTP请求头中的单行头部字段
 * 
 * 该函数解析HTTP头中的一行，格式为"key: value"。
 * 支持处理value前导空白字符的去除。
 * 
 * @param headerLine 要解析的头部行字符串视图
 * @return 解析成功返回true，失败返回false
 * 
 * @note HTTP头行的格式为：key: value
 *       value前可能有空格或制表符，这些会被去除
 *       key不能为空
 */
bool HttpContext::parseHeaderLine(std::string_view headerLine)
{
    // 查找冒号位置，作为key和value的分隔符
    std::size_t colon = headerLine.find(':');
    if (colon == std::string_view::npos)
    {
        // 如果没有找到冒号，格式错误
        return false;
    }

    // 冒号前面是key
    std::string_view key = headerLine.substr(0, colon);

    // 冒号后面是value
    std::string_view value = headerLine.substr(colon + 1);

    // 去掉value前面的空格或制表符
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t'))
    {
        value.remove_prefix(1);
    }

    // 检查key是否为空
    if (key.empty())
    {
        return false;
    }

    // 将解析出的key-value对添加到请求头中
    if (!request_.addHeader(key, value))
    {
        return false;
    }

    return true;
}


/**
 * @brief 解析HTTP请求的请求行和头部字段
 * 
 * 该函数负责解析HTTP请求的首行（请求行）和所有头部字段。
 * 解析流程如下：
 * 1. 首先解析请求行（第一行）
 * 2. 然后逐行解析头部字段，直到遇到空行
 * 
 * @param headerPart 包含请求行和头部的字符串视图
 * @return 解析成功返回true，失败返回false
 * 
 * @note 该函数假设headerPart已经去除了最后的\r\n\r\n
 */
bool HttpContext::parseRequestLineAndHeaders(std::string_view headerPart)
{
    // 查找第一行的结束位置（\r\n）
    std::size_t lineEndPos = headerPart.find("\r\n");

    // 如果找不到行结束标记，说明格式错误
    if (lineEndPos == std::string_view::npos)
    {
        return false;
    }

    // 提取请求行
    std::string_view requestLine = headerPart.substr(0, lineEndPos);

    // 解析请求行（方法、URI、版本）
    if (!parseRequestLine(requestLine))
    {
        return false;
    }

    // 定位到第一个头部字段
    std::size_t pos = lineEndPos + 2;

    // 循环解析所有头部字段
    while (pos < headerPart.size())
    {
        // 查找下一行的结束位置
        std::size_t nextLineEnd = headerPart.find("\r\n", pos);
        
        std::string_view headerLine;
        // 处理最后一行（可能没有\r\n）
        if (nextLineEnd == std::string_view::npos)
        {
            headerLine = headerPart.substr(pos);
            pos = headerPart.size();
        }
        else
        {
            headerLine = headerPart.substr(pos, nextLineEnd - pos);
            pos = nextLineEnd + 2;
        }

        // 解析非空的头部字段
        if (!headerLine.empty())
        {
            if (!parseHeaderLine(headerLine))
            {
                return false;
            }
        }
    }

    // 所有字段解析成功
    return true;
}


/**
 * @brief 解析HTTP请求
 * 
 * 该函数从输入缓冲区中解析HTTP请求，支持解析请求行、头部和消息体。
 * 采用状态机模式，分两个阶段进行解析：
 * 1. 解析请求行和头部
 * 2. 解析消息体
 * 
 * @param inputBuffer 输入缓冲区指针
 * @return 解析结果
 * - PARSE_OK: 解析完成
 * - PARSE_AGAIN: 需要更多数据
 * - PARSE_ERROR: 解析错误
 */
HttpContext::ParseResult HttpContext::parseRequest(Buffer* inputBuffer)
{
    // 检查输入缓冲区是否有效
    if (inputBuffer == nullptr)
    {
        return HttpContext::ParseResult::PARSE_ERROR;
    }

    // 第一阶段：解析请求行和头部
    if (state_ == HttpContext::ParseState::PARSE_REQUEST_LINE_AND_HEADERS)
    {
        // 获取可读数据的字符串视图
        std::string_view readable_str(inputBuffer->peek(), inputBuffer->readable());

        // 查找头部结束标记（\r\n\r\n）
        std::size_t headerEndPos = readable_str.find("\r\n\r\n");
        
        // 如果找不到头部结束标记
        if (headerEndPos == std::string_view::npos)
        {
            // 检查头部是否超过最大限制
            if (inputBuffer->readable() > kMaxHeaderSize)
            {
                return HttpContext::ParseResult::PARSE_ERROR;
            }
            // 需要更多数据才能继续解析
            return HttpContext::ParseResult::PARSE_AGAIN;
        }
        
        // 检查头部大小是否超过限制
        if (headerEndPos + 4 > kMaxHeaderSize)
        {
            return HttpContext::ParseResult::PARSE_ERROR;
        }

        // 提取头部部分进行解析
        std::string_view headerPart = readable_str.substr(0, headerEndPos);

        // 解析请求行和头部
        if (!parseRequestLineAndHeaders(headerPart))
        {
            return HttpContext::ParseResult::PARSE_ERROR;
        }

        // 移除已解析的头部数据
        inputBuffer->retrieve(headerEndPos + 4);
           
        // 如果没有消息体，解析完成
        if (request_.contentLength() == 0)
        {
            return HttpContext::ParseResult::PARSE_OK;
        }

        // 检查消息体大小是否超过限制
        if (request_.contentLength() > kMaxBodySize)
        {
            return ParseResult::PARSE_ERROR;
        }

        // 进入消息体解析阶段
        state_ = ParseState::PARSE_BODY;
    }

    // 第二阶段：解析消息体
    if (state_ == HttpContext::ParseState::PARSE_BODY)
    {
        std::size_t bodyLength = request_.contentLength();

        // 检查是否有足够的数据解析消息体
        if (inputBuffer->readable() < bodyLength)
        {
            return HttpContext::ParseResult::PARSE_AGAIN;
        }

        // 提取并设置消息体
        std::string_view body(inputBuffer->peek(), bodyLength);
        request_.setBody(body);

        // 移除已解析的消息体数据
        inputBuffer->retrieve(bodyLength);

        // 重置解析状态，准备下一个请求
        state_ = ParseState::PARSE_REQUEST_LINE_AND_HEADERS;

        return HttpContext::ParseResult::PARSE_OK;
    }

    // 其他情况返回错误
    return HttpContext::ParseResult::PARSE_ERROR;
}

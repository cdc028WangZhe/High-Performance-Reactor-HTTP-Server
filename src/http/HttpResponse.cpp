#include "reactornet/http/HttpResponse.h"
#include "reactornet/http/HttpUtil.h"

/**
 * 设置HTTP响应的版本号
 * @param version HTTP协议版本字符串，如"HTTP/1.1"
 */
void HttpResponse::setVersion(const std::string& version) 
{
    // 将传入的版本号字符串赋值给类的成员变量version_
      version_ = version;    
}

/**
 * 设置HTTP响应状态码
 * @param code HTTP响应状态码，使用HttpResponse::StatusCode枚举类型
 */
void HttpResponse::setStatusCode(HttpResponse::StatusCode code)
{
      statusCode_ = code;  // 将传入的状态码赋值给成员变量statusCode_
}

/**
 * 设置HTTP响应头
 * @param key 头部字段的键
 * @param value 头部字段的值
 */
void HttpResponse::setHeader(const std::string& key, const std::string& value)
{
      // 将键值对存入headers_映射中
      headers_[key] = value;
}

void HttpResponse::setBody(const std::string& body)
{
      body_ = body;
}

/**
 * 将HttpResponse对象转换为HTTP响应字符串的表示形式
 * @return 返回格式化的HTTP响应字符串，包含状态行、头部和消息体
 */
std::string HttpResponse::toString() const
{
    // 构建HTTP响应状态行，包含版本号、状态码和状态描述
    std::string response_line = version_ + " " +
        std::to_string(static_cast<int>(statusCode_)) + " " + // 将状态码转换为字符串
        HttpUtil::statusMessage(static_cast<int>(statusCode_)) + "\r\n"; // 获取状态码对应的状态描述

    // 构建HTTP头部字符串
    std::string headers_str;
    // 遍历headers_映射，将每个头部字段添加到headers_str中
    for (const auto& h : headers_)
    {
        headers_str += h.first + ": " + h.second + "\r\n"; // 格式为"字段名: 字段值\r\n"
    }

    // 添加Content-Length头部字段，表示消息体的长度
    headers_str += "Content-Length: " + std::to_string(body_.size()) + "\r\n";

    // 返回完整的HTTP响应字符串：状态行 + 头部 + 空行 + 消息体
    return response_line + headers_str + "\r\n" + body_;
}
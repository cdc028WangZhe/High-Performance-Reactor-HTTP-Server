#pragma once

#include <unordered_map>
#include <string>

class HttpResponse
{
    public:
  
    // 默认构造与析构函数
    HttpResponse() = default;
    ~HttpResponse() = default;
    
    // HTTP 响应状态码枚举
    // 使用 enum class (强类型枚举) 避免命名冲突，且底层值与标准 HTTP 状态码一致
    enum class StatusCode
    {
        OK = 200,                    // 请求成功
        BAD_REQUEST = 400,           // 错误的请求（客户端请求语法错误）
        FORBIDDEN = 403,             // 禁止访问（服务器拒绝执行）
        NOT_FOUND = 404,             // 找不到资源
        METHOD_NOT_ALLOWED = 405,    // 方法不允许（如：该URL只支持GET，但客户端发了POST）
        PAYLOAD_TOO_LARGE = 413,     // 请求实体过大
        INTERNAL_SERVER_ERROR = 500, // 服务器内部错误
        NOT_IMPLEMENTED = 501        // 服务器不支持该请求方法
    };
        
    // 设置 HTTP 协议版本，通常为 "HTTP/1.1" 或 "HTTP/1.0"
    void setVersion(const std::string&);
   
    // 设置 HTTP 响应状态码
    void setStatusCode(StatusCode);

    // 设置 HTTP 响应头部字段
    // key: 头部字段名，如 "Content-Type", "Content-Length", "Set-Cookie"
    // value: 头部字段值，如 "text/html", "12345"
    void setHeader(const std::string& key, const std::string& value);

    // 设置 HTTP 响应体（报文主体）
    // 通常是 HTML 文本、JSON 数据或文件的二进制内容
    void setBody(const std::string&);

    // 将当前的响应对象序列化为符合 HTTP 协议规范的字符串
    // 内部会按照 "状态行 + 首部行 + 空行 + 响应体" 的格式拼接并返回
    std::string toString() const;   

    private:
    
    // 响应状态码，默认为 200 (OK)
    StatusCode statusCode_ = StatusCode::OK;   
    
    // 响应头部字典，存储所有的 Header 键值对
    std::unordered_map<std::string, std::string> headers_;
    
    // 响应体内容
    std::string body_;
    
    // HTTP 协议版本，默认为 "HTTP/1.1"
    std::string version_ = "HTTP/1.1";
};
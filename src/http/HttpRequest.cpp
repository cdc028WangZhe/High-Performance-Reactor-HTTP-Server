#include "reactornet/http/HttpRequest.h"
#include "reactornet/http/HttpUtil.h"

#include <string_view>
#include <limits>


namespace
{
/**
 * @brief 将字符串转换为无符号整数（std::size_t）
 * 
 * 该函数将只包含数字的字符串转换为std::size_t类型。
 * 实现了严格的输入验证，确保转换的安全性。
 * 
 * @param value 要转换的字符串视图
 * @param result 转换结果（输出参数）
 * @return 转换成功返回true，失败返回false
 * 
 * @note 失败的情况包括：
 *       - 输入字符串为空
 *       - 字符串包含非数字字符
 *       - 数字超出std::size_t的范围
 */
bool parseSizeT(std::string_view value, std::size_t& result)
{
    // 检查输入是否为空
    if (value.empty())
    {
        return false;
    }

    std::size_t number = 0;

    // 遍历字符串中的每个字符
    for (char ch : value)
    {
        // 检查字符是否为数字
        if (ch < '0' || ch > '9')
        {
            return false;
        }

        // 将字符转换为对应的数字
        std::size_t digit = static_cast<std::size_t>(ch - '0');

        // 检查是否会发生整数溢出
        if (number > (std::numeric_limits<std::size_t>::max() - digit) / 10)
        {
            return false;
        }

        // 更新转换结果
        number = number * 10 + digit;
    }

    // 设置输出参数
    result = number;
    return true;
}

}

/**
 * @brief 设置HTTP请求方法
 * 
 * 该函数将字符串形式的HTTP方法转换为枚举类型。
 * 支持的HTTP方法包括：GET、POST、PUT、DELETE、HEAD。
 * 如果输入的方法不被支持，将设置为Invalid并返回false。
 * 
 * @param method HTTP方法的字符串视图
 * @return 设置成功返回true，失败返回false
 * 
 * @note 方法名是大小写敏感的，必须使用大写字母
 *       例如："GET"有效，"get"或"Get"无效
 */
bool HttpRequest::setMethod(std::string_view method)
{
    // 检查并设置GET方法
    if (method == "GET")
    {
        method_ = Method::Get;
    }
    // 检查并设置POST方法
    else if (method == "POST")
    {
        method_ = Method::Post;
    }
    // 检查并设置PUT方法
    else if (method == "PUT")
    {
        method_ = Method::Put;
    }
    // 检查并设置DELETE方法
    else if (method == "DELETE")
    {
        method_ = Method::Delete;
    }
    // 检查并设置HEAD方法
    else if (method == "HEAD")
    {
        method_ = Method::Head;
    }
    // 如果方法不被支持
    else
    {
        method_ = Method::Invalid;
        return false;
    }

    return true;
}


/**
 * @brief 设置HTTP请求的方法
 * @param method HTTP请求方法，如GET、POST等
 */
void HttpRequest::setMethod(HttpRequest::Method method) 
{
    method_ = method;  // 将传入的method参数赋值给类的成员变量method_
}

/**
 * 获取HTTP请求方法
 * @return 返回HTTP请求方法，如GET、POST等
 */
HttpRequest::Method HttpRequest::getMethod() const
{
    return method_;  // 返回存储的请求方法
}

void HttpRequest::setPath(std::string_view path)
{
    path_.assign(path.data(), path.size());
}

const std::string& HttpRequest::getPath() const
{
    return path_;
}

bool HttpRequest::setVersion(std::string_view version)
{
    if (version != "HTTP/1.1" && version != "HTTP/1.0")
    {
    return false;
    }
    
    version_.assign(version.data(), version.size());

    return true;
}

const std::string& HttpRequest::getVersion() const
{
    return version_;
}

/**
 * @brief 添加HTTP请求头
 * 
 * 该函数向HTTP请求添加一个头部字段。
 * HTTP头部字段名不区分大小写，函数会自动转换为小写存储。
 * 特殊处理"content-length"头部，将其值转换为整数存储。
 * 
 * @param key 头部字段名
 * @param value 头部字段值
 * @return 添加成功返回true，失败返回false
 * 
 * @note 失败的情况：
 *       - key为空
 *       - content-length的值不是有效的数字
 * 
 * @example
 * 添加普通头部：
 * addHeader("Content-Type", "text/html");
 * 
 * 添加Content-Length：
 * addHeader("Content-Length", "1024");
 */
bool HttpRequest::addHeader(std::string_view key, std::string_view value)
{
    // 检查头部字段名是否为空
    if (key.empty())
    {
        return false;
    }

    // 将头部字段名转换为小写（HTTP头部不区分大小写）
    std::string lowerKey = HttpUtil::toLowerCopy(key);

    // 特殊处理Content-Length头部
    if (lowerKey == "content-length")
    {
        std::size_t len = 0;
        // 将值解析为无符号整数
        if (!parseSizeT(value, len))
        {
            return false;
        }
        // 更新内容长度
        contentLength_ = len;
    }

    // 存储头部字段（键为小写，值为原始字符串）
    headers_[lowerKey] = std::string(value);
    return true;
}


/**
 * 获取指定HTTP头的值
 * @param key 要获取的HTTP头的键名
 * @return 对应HTTP头的值，如果不存在则返回空字符串
 */
std::string HttpRequest::getHeader(const std::string& key) const
{
    // 将键名转换为小写，以便进行不区分大小写的比较
    std::string lowerKey = HttpUtil::toLowerCopy(key);

    // 在headers_映射中查找小写键名
    auto it = headers_.find(lowerKey);
    // 如果找到对应的键
    if (it != headers_.end())
    {
        // 返回对应的值
        return it->second;
    }

    // 如果未找到，返回空字符串
    return "";
}

void HttpRequest::setBody(std::string_view body)
{
    body_.assign(body.data(), body.size());
}

const std::string& HttpRequest::getBody() const
{
     return body_;
}

/**
 * 重置HTTP请求对象的各个成员变量为初始状态
 * 该方法用于清空或重置HTTP请求的所有数据，以便可以重用该对象
 */
void HttpRequest::reset()
{
    method_ = Method::Invalid;    // 设置HTTP方法为无效状态
    path_ = "";                   // 清空请求路径
    version_ = "";                // 清空HTTP版本
    headers_.clear();             // 清空所有请求头
    body_ = "";                   // 清空请求体
    contentLength_ = 0;          // 设置内容长度为0
}

/**
 * 将HTTP方法枚举转换为对应的字符串表示
 * @return 返回HTTP方法的字符串表示，如果方法无效则返回"INVALID"
 */
const char* HttpRequest::methodToString() const
{
    switch (method_)  // 根据method_的值进行判断
    {
    case Method::Get:    // 如果是Get方法
        return "GET";    // 返回"GET"字符串
    case Method::Post:   // 如果是Post方法
        return "POST";   // 返回"POST"字符串
    case Method::Put:    // 如果是Put方法
        return "PUT";    // 返回"PUT"字符串
    case Method::Delete: // 如果是Delete方法
        return "DELETE";
    case Method::Head:   // 如果是Head方法
        return "HEAD";   // 返回"HEAD"字符串
    default:             // 其他情况（无效方法）
        return "INVALID"; // 返回"INVALID"字符串
    }
}

/**
 * @brief 获取HTTP请求的内容长度
 * @return 返回HTTP请求的内容长度值
 */
std::size_t HttpRequest::contentLength() const
{
    return contentLength_;  // 返回成员变量contentLength_的值
}

   
#pragma once

#include <unordered_map>
#include <string>
#include <string_view>
#include <cstddef>

class HttpRequest 
{
   public:

   // 默认构造与析构函数
   HttpRequest() = default;
   ~HttpRequest() = default;
   
   // HTTP 请求方法枚举
   // 使用 enum class (强类型枚举) 避免与全局命名空间冲突
   enum class Method
   {
      Invalid, // 无效/未设置的方法，用于标记解析失败或初始状态
      Get,     // 请求获取资源
      Post,    // 提交数据/创建资源
      Put,     // 更新/替换资源
      Delete,  // 删除资源
      Head     // 请求获取资源的响应头（无响应体）
   };

   // ==================== 请求行相关接口 ====================

   // 设置请求方法（从字符串解析）
   // method: 如 "GET", "POST" 等字符串视图
   // 返回值: 解析成功返回 true，无法识别的方法返回 false
   bool setMethod(std::string_view method);
   
   // 直接设置请求方法（使用枚举值）
   void setMethod(Method m);
   
   // 获取当前请求的方法枚举
   Method getMethod() const;

   // 设置请求路径（URI）
   // path: 请求的资源路径，如 "/index.html?name=user"
   void setPath(std::string_view path);
   
   // 获取请求路径
   const std::string& getPath() const;

   // 设置 HTTP 协议版本
   // version: 如 "HTTP/1.1", "HTTP/1.0"
   // 返回值: 版本格式是否合法
   bool setVersion(std::string_view version);
   
   // 获取 HTTP 协议版本
   const std::string& getVersion() const;

   // ==================== 请求头相关接口 ====================

   // 添加一个请求头键值对
   // 由 HttpContext 逐行解析头部时调用
   // key: 头部字段名（如 "Content-Type"）
   // value: 头部字段值（如 "application/json"）
   // 返回值: 添加是否成功（例如可能存在格式校验失败）
   bool addHeader(std::string_view key, std::string_view value);
   
   // 根据键名获取头部字段值
   // 如果键名不存在，返回空字符串（注意：无法区分值为空的头部和不存在的头部）
   std::string getHeader(const std::string& key) const;

   // ==================== 请求体相关接口 ====================

   // 设置请求体内容
   // body: 请求体的字符串视图（如 POST 表单数据或 JSON 负载）
   void setBody(std::string_view body);
   
   // 获取请求体内容
   const std::string& getBody() const;

   // ==================== 辅助与控制接口 ====================

   // 重置请求对象状态
   // 用于 HTTP Keep-Alive 长连接，在处理完一个请求后清空旧数据，
   // 准备复用该对象解析同一个 TCP 连接上的下一个请求
   void reset();
    
   // 将当前的方法枚举转换为字符串字面量指针
   // 返回值: 如 "GET", "POST" 等。返回的是常量字符串的指针，零构造开销，效率极高
   const char* methodToString() const;

   // 获取 Content-Length 的值
   // 优先从缓存变量 contentLength_ 获取，避免重复进行字符串到整数的转换
   std::size_t contentLength() const;

   private:
   
   // 请求方法，默认为 Invalid
   Method method_ = Method::Invalid;
   
   // 请求路径（URI）
   std::string path_;
   
   // HTTP 协议版本
   std::string version_;
   
   // 请求头部字典，存储所有的 Header 键值对
   std::unordered_map<std::string, std::string> headers_;
   
   // 请求体内容
   std::string body_;
   
   // 缓存 Content-Length 的数值
   // 避免每次需要请求体长度时都去 headers_ 中查找并做 std::stoul 转换，提升性能
   std::size_t contentLength_ = 0;
};
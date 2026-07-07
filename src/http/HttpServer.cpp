#include "reactornet/http/HttpServer.h"
#include "reactornet/net/server/TcpServer.h"
#include "reactornet/http/HttpContext.h"
#include "reactornet/http/HttpRequest.h"
#include "reactornet/http/HttpResponse.h"
#include "reactornet/http/HttpUtil.h"

#include <utility>
#include <any>
#include <cstddef>
#include <unordered_map>

/**
 * @brief HTTP服务器构造函数
 * 
 * 初始化HTTP服务器，设置回调函数和请求处理器。
 * 使用线程池处理并发请求，支持静态文件服务和动态计算服务。
 * 
 * @param loop 事件循环指针，用于网络事件处理
 * @param ip 监听的IP地址
 * @param port 监听的端口号
 * @param numThreads 工作线程数量，0表示单线程模式
 * @param documentRoot 静态文件的根目录
 * 
 * @note 使用移动语义传递字符串参数，避免不必要的拷贝
 *       初始化文件缓存，大小为64个条目
 */
HttpServer::HttpServer(EventLoop* loop, std::string ip, uint16_t port, int numThreads, std::string documentRoot)
    : server_(std::move(ip), port, loop, numThreads),      // 初始化TCP服务器
      documentRoot_(std::move(documentRoot)),             // 设置文档根目录
      fileCache_(64)                                     // 初始化文件缓存
{
    // 设置连接回调函数
    server_.setConnectionCallback(
        [this](TcpConnection&conn) {
            onConnection(conn);  // 处理新连接
        });

    // 设置消息回调函数
    server_.setMessageCallback(
        [this](const TcpConnectionPtr& conn,Buffer* inputBuffer) {
            onMessage(conn, inputBuffer);  // 处理HTTP请求
        });

    // 添加POST请求处理器
    addPostHandler("/calculate",
        [this](const HttpRequest& request,HttpResponse& response) {
            handleCalculateRequest(request, response);  // 处理计算请求
        });
}



void HttpServer::start()
{
    server_.start();
}


/**
 * 处理新连接的回调函数
 * 当有新的TCP连接建立或断开时被调用
 * @param conn TCP连接对象的引用
 */
void HttpServer::onConnection(TcpConnection& conn)
{
    // 如果连接已建立（客户端成功连接）
    if (conn.connected())
    {
        // 为该连接设置HTTP上下文，用于存储HTTP请求相关的状态和信息
        conn.setContext(HttpContext());
        // 设置连接的最大输入缓冲区大小为HTTP上下文定义的最大值
        conn.setMaxInputBufferSize(HttpContext::kMaxInputBufferSize);
    }
}

/**
 * @brief 处理HTTP GET请求
 * 
 * 该函数处理静态资源请求，支持以下功能：
 * - URL解码和路径安全检查
 * - 静态文件缓存
 * - 自定义404页面
 * 
 * 处理流程：
 * 1. 解码URL并验证路径安全性
 * 2. 构建文件路径
 * 3. 查找文件缓存
 * 4. 如果缓存未命中，从磁盘读取并缓存
 * 5. 处理404错误
 * 
 * @param request HTTP请求对象
 * @param response HTTP响应对象
 */
void HttpServer::handleGetRequest(const HttpRequest& request, HttpResponse& response)
{
    // 1. URL解码
    std::string decodePath;
    // 解码URL路径
    if (!HttpUtil::urlDecode(request.getPath(), decodePath))
    {
        // URL解码失败，返回400错误
        response.setStatusCode(HttpResponse::StatusCode::BAD_REQUEST);
        response.setBody("Bad Request");
        response.setHeader("Content-Type", "text/plain; charset=utf-8");
        return;
    }

    // 2. 移除查询参数（?之后的内容）
    std::size_t queryPos = decodePath.find('?');
    if (queryPos != std::string::npos)
    {
        decodePath = decodePath.substr(0, queryPos);
    }

    // 3. 路径安全检查
    if (!HttpUtil::isSafePath(decodePath))
    {
        // 路径不安全，返回403错误
        response.setStatusCode(HttpResponse::StatusCode::FORBIDDEN);
        response.setBody("Forbidden");
        response.setHeader("Content-Type", "text/plain; charset=utf-8");
        return;
    }

    // 4. 构建相对文件路径
    std::string relativePath;
    if (decodePath == "/")
    {
        relativePath = "index.html";  // 根路径映射到index.html
    }
    else
    {
        relativePath = decodePath.substr(1);  // 移除开头的'/'
    }

    // 5. 构建完整文件路径
    std::string filePath = documentRoot_ + "/" + relativePath;

    // 6. 查找文件缓存
    StaticFileCache::CachedFile file;
    // 6.1 先查目标静态资源缓存
    if (fileCache_.get(filePath, file))
    {
        // 缓存命中，直接返回
        response.setStatusCode(HttpResponse::StatusCode::OK);
        response.setHeader("Content-Type", file.contentType);
        response.setBody(file.body);
        return;
    }

    // 6.2 缓存未命中，从磁盘读取
    std::string body;
    if (HttpUtil::readFile(filePath, body))
    {
        // 读取成功，存入缓存
        file.body = std::move(body);
        file.contentType = HttpUtil::getContentType(filePath);
        fileCache_.put(filePath, file);

        // 返回文件内容
        response.setStatusCode(HttpResponse::StatusCode::OK);
        response.setHeader("Content-Type", file.contentType);
        response.setBody(file.body);
        return;
    }

    // 7. 处理404错误
    response.setStatusCode(HttpResponse::StatusCode::NOT_FOUND);

    // 7.1 尝试获取自定义404页面
    std::string notFoundPath = documentRoot_ + "/404.html";
    StaticFileCache::CachedFile notFoundFile;

    // 7.2 先查404页面缓存
    if (fileCache_.get(notFoundPath, notFoundFile))
    {
        // 404页面缓存命中
        response.setHeader("Content-Type", notFoundFile.contentType);
        response.setBody(notFoundFile.body);
        return;
    }

    // 7.3 404页面缓存未命中，从磁盘读取
    std::string notFoundBody;
    if (HttpUtil::readFile(notFoundPath, notFoundBody))
    {
        // 读取成功，存入缓存
        notFoundFile.body = std::move(notFoundBody);
        notFoundFile.contentType = HttpUtil::getContentType(notFoundPath);
        fileCache_.put(notFoundPath, notFoundFile);

        // 返回404页面
        response.setHeader("Content-Type", notFoundFile.contentType);
        response.setBody(notFoundFile.body);
        return;
    }

    // 7.4 404页面不存在，返回简单的HTML错误信息
    response.setHeader("Content-Type", "text/html; charset=utf-8");
    response.setBody("<h1>404 Not Found</h1>");
}

/**
 * @brief 处理HTTP请求
 * 
 * 该函数作为HTTP服务器的请求分发器，根据请求方法将请求路由到相应的处理函数。
 * 支持的HTTP方法包括：
 * - GET：处理获取资源的请求
 * - POST：处理提交数据的请求
 * - HEAD：处理获取资源头部信息的请求（复用GET逻辑但不返回响应体）
 * 
 * 对于不支持的HTTP方法，返回405 METHOD_NOT_ALLOWED错误。
 * 
 * @param request HTTP请求对象，包含请求的所有信息
 * @param response HTTP响应对象，用于构建响应
 */
void HttpServer::handleRequest(const HttpRequest& request, HttpResponse& response)
{
    // 根据请求方法分发到相应的处理函数
    switch (request.getMethod())
    {
    // 处理GET请求
    case HttpRequest::Method::Get:
        handleGetRequest(request, response);
        break;

    // 处理POST请求
    case HttpRequest::Method::Post:
        handlePostRequest(request, response);
        break;

    // 处理HEAD请求
    case HttpRequest::Method::Head:
        // HEAD请求与GET请求类似，但不返回响应体
        handleGetRequest(request, response);
        response.setBody("");  // 清空响应体
        break;

    // 处理不支持的HTTP方法
    default:
        // 设置状态码为405 METHOD_NOT_ALLOWED
        response.setStatusCode(HttpResponse::StatusCode::METHOD_NOT_ALLOWED);
        // 设置错误消息
        response.setBody("Method Not Allowed");
        // 设置内容类型为纯文本
        response.setHeader("Content-Type", "text/plain; charset=utf-8");
        break;
    }
}


/**
 * 处理HTTP POST请求的函数
 * @param request HTTP请求对象，包含请求的所有信息
 * @param response HTTP响应对象，用于构建和发送响应
 */
void HttpServer::handlePostRequest(const HttpRequest& request, HttpResponse& response)
{

    // 从请求中获取请求路径
    std::string path = request.getPath();

    // 检查路径中是否包含查询参数（即问号?后面的部分）
   std::size_t queryPos = path.find('?');
   if (queryPos != std::string::npos)
   {
        // 如果存在查询参数，则截取路径部分（去掉查询参数）
      path = path.substr(0, queryPos);
   }

    // 在已注册的POST处理器映射中查找当前路径对应的处理器
    auto it = postHandlers_.find(path);
    if (it == postHandlers_.end())
    {
        // 如果未找到对应的处理器，返回404错误
        response.setStatusCode(HttpResponse::StatusCode::NOT_FOUND);
        response.setHeader("Content-Type", "text/plain; charset=utf-8");
        response.setBody("Post Handler Not Found");
        return;
    }

    // 调用找到的处理器处理请求
    it->second(request, response);
}

void HttpServer::addPostHandler(std::string path, RequestHandler handler)
{
    postHandlers_[std::move(path)] = std::move(handler);
}

/**
 * @brief 处理HTTP请求消息
 * 
 * 该函数是HTTP服务器的核心消息处理函数，负责：
 * 1. 解析HTTP请求
 * 2. 生成HTTP响应
 * 3. 管理连接状态和生命周期
 * 4. 处理请求超时和错误情况
 * 5. 控制单次事件循环中的最大处理请求数
 * 
 * @param conn TCP连接指针
 * @param inputBuffer 输入缓冲区指针
 * 
 * @note 该函数在事件循环线程中执行，需要注意：
 *       - 检查连接状态
 *       - 控制处理时间
 *       - 正确处理错误情况
 *       - 管理定时器生命周期
 */
void HttpServer::onMessage(const TcpConnectionPtr& conn, Buffer* inputBuffer)
{
    // 检查连接和缓冲区是否有效
    if (conn == nullptr || inputBuffer == nullptr)
    {
        return;
    }

    // 从连接上下文中获取HttpContext
    HttpContext& context = std::any_cast<HttpContext&>(conn->getContext());

    // 单次事件循环中处理的最大请求数限制
    static constexpr std::size_t kMaxRequestsPerEvent = 16;

    std::size_t handledRequests = 0;
    
    // 启动请求组装定时器
    conn->startAssembleTimer();

    // 处理请求循环
    while (conn->connected() && handledRequests < kMaxRequestsPerEvent)
    {
        // 解析HTTP请求
        HttpContext::ParseResult result = context.parseRequest(inputBuffer);

        // 解析成功
        if (result == HttpContext::ParseResult::PARSE_OK)
        {
            const HttpRequest& request = context.getRequest();

            // 创建响应对象
            HttpResponse response;

            // 设置HTTP版本，如果请求中没有指定则使用HTTP/1.1
            if (!request.getVersion().empty())
            {
                response.setVersion(request.getVersion());
            }
            else
            {
                response.setVersion("HTTP/1.1");
            }
          
            // 处理请求并生成响应
            handleRequest(request, response);

            // 发送响应
            conn->send(response.toString());

            // 重置上下文，准备处理下一个请求
            context.reset();
            
            // 如果缓冲区中没有数据了，清除定时器
            if (inputBuffer->readable() == 0) 
            {
                conn->clearAssembleTimer();
            }

            // 增加已处理请求数
            ++handledRequests;
            continue;
        }

        // 需要更多数据才能继续解析
        if (result == HttpContext::ParseResult::PARSE_AGAIN)
        {
            break;
        }

        // 解析错误
        if (result == HttpContext::ParseResult::PARSE_ERROR)
        {
            HttpResponse response;

            // 设置响应版本
            response.setVersion(context.getRequest().getVersion());
            // 设置错误状态码
            response.setStatusCode(HttpResponse::StatusCode::BAD_REQUEST);
            // 设置内容类型
            response.setHeader("Content-Type", "text/plain; charset=utf-8");
            // 设置连接为关闭
            response.setHeader("Connection", "close");
            // 设置错误消息
            response.setBody("Bad Request");

            // 发送错误响应
            conn->send(response.toString());

            // 重置上下文并清除定时器
            context.reset();
            conn->clearAssembleTimer();
            // 关闭连接
            conn->shutdown();
            return;
        }
    }

    // 循环退出后的处理：检查请求是否超时
    if (conn->connected() && inputBuffer->readable() > 0 && conn->isAssembleTimeout())
    {
        HttpResponse response;

        // 设置响应版本
        response.setVersion(context.getRequest().getVersion());
        // 设置错误状态码
        response.setStatusCode(HttpResponse::StatusCode::BAD_REQUEST);
        // 设置内容类型
        response.setHeader("Content-Type", "text/plain; charset=utf-8");
        // 设置连接为关闭
        response.setHeader("Connection", "close");
        // 设置超时错误消息
        response.setBody("Request assemble timeout");
        // 发送错误响应
        conn->send(response.toString());

        // 重置上下文并清除定时器
        context.reset();
        conn->clearAssembleTimer();
        // 关闭连接
        conn->shutdown();
        return;
    }

    // 如果达到最大请求数限制且还有数据未处理
    if (handledRequests >= kMaxRequestsPerEvent && 
        conn->connected() && inputBuffer->readable() > 0)
    {
        // 将剩余处理任务放入事件队列，在下一个事件循环中处理
        conn->getLoop()->queueInLoop(
            [this, conn, inputBuffer]() {
                if (conn->connected())
                {
                    onMessage(conn, inputBuffer);
                }
            });
    }
}

/**
 * @brief 处理数学计算请求
 * 
 * 该函数处理POST请求中的数学计算参数，支持基本四则运算。
 * 请求格式应为表单数据，包含以下参数：
 * - left: 左操作数
 * - op: 运算符（+、-、*、/）
 * - right: 右操作数
 * 
 * @param request HTTP请求对象，包含请求的所有信息
 * @param response HTTP响应对象，用于构建响应
 * 
 * @note 错误处理：
 *       - 参数缺失：返回400错误和"Missing Parameter"
 *       - 数值格式错误：返回400错误和"Invalid Number"
 *       - 运算符无效：返回400错误和"Invalid Operator"
 *       - 除零错误：返回400错误和"Divide By Zero"
 */
void HttpServer::handleCalculateRequest(const HttpRequest& request, HttpResponse& response)
{
    // 存储解析后的参数
    std::unordered_map<std::string, std::string> params;

    // 获取请求体
    const std::string& body = request.getBody();

    // 解析请求体中的参数
    std::size_t pos = 0;
    while (pos < body.size())
    {
        // 查找下一个参数分隔符（&）
        std::size_t ampPos = body.find('&', pos);

        // 提取单个参数对
        std::string pair;
        if (ampPos == std::string::npos)
        {
            // 最后一个参数
            pair = body.substr(pos);
            pos = body.size();
        }
        else
        {
            // 中间参数
            pair = body.substr(pos, ampPos - pos);
            pos = ampPos + 1;
        }

        // 查找键值分隔符（=）
        std::size_t eqPos = pair.find('=');
        if (eqPos == std::string::npos)
        {
            // 参数格式错误
            response.setStatusCode(HttpResponse::StatusCode::BAD_REQUEST);
            response.setHeader("Content-Type", "text/plain; charset=utf-8");
            response.setBody("Bad Request");
            return;
        }

        // 分离键和值
        std::string key = pair.substr(0, eqPos);
        std::string value = pair.substr(eqPos + 1);

        // URL解码
        std::string decodedValue;
        if (!HttpUtil::urlDecode(value, decodedValue))
        {
            // URL解码失败
            response.setStatusCode(HttpResponse::StatusCode::BAD_REQUEST);
            response.setHeader("Content-Type", "text/plain; charset=utf-8");
            response.setBody("Bad Request");
            return;
        }

        // 存储参数
        params[key] = decodedValue;
    }

    // 检查必需参数是否存在
    if (params.find("left") == params.end() ||
        params.find("op") == params.end() ||
        params.find("right") == params.end())
    {
        response.setStatusCode(HttpResponse::StatusCode::BAD_REQUEST);
        response.setHeader("Content-Type", "text/plain; charset=utf-8");
        response.setBody("Missing Parameter");
        return;
    }

    // 转换数值参数
    double left = 0.0;
    double right = 0.0;

    try
    {
        left = std::stod(params["left"]);
        right = std::stod(params["right"]);
    }
    catch (...)
    {
        // 数值转换失败
        response.setStatusCode(HttpResponse::StatusCode::BAD_REQUEST);
        response.setHeader("Content-Type", "text/plain; charset=utf-8");
        response.setBody("Invalid Number");
        return;
    }

    // 获取运算符
    const std::string& opStr = params["op"];
    if (opStr.size() != 1)
    {
        // 运算符格式错误
        response.setStatusCode(HttpResponse::StatusCode::BAD_REQUEST);
        response.setHeader("Content-Type", "text/plain; charset=utf-8");
        response.setBody("Invalid Operator");
        return;
    }

    char op = opStr[0];
    double result = 0.0;

    // 执行计算
    switch (op)
    {
    case '+':
        result = left + right;
        break;

    case '-':
        result = left - right;
        break;

    case '*':
        result = left * right;
        break;

    case '/':
        // 检查除零
        if (right == 0.0)
        {
            response.setStatusCode(HttpResponse::StatusCode::BAD_REQUEST);
            response.setHeader("Content-Type", "text/plain; charset=utf-8");
            response.setBody("Divide By Zero");
            return;
        }
        result = left / right;
        break;

    default:
        // 无效运算符
        response.setStatusCode(HttpResponse::StatusCode::BAD_REQUEST);
        response.setHeader("Content-Type", "text/plain; charset=utf-8");
        response.setBody("Invalid Operator");
        return;
    }

    // 构造响应体
    std::string resultBody =
        std::to_string(left) + " " +
        std::string(1, op) + " " +
        std::to_string(right) + " = " +
        std::to_string(result);

    // 设置响应
    response.setStatusCode(HttpResponse::StatusCode::OK);
    response.setHeader("Content-Type", "text/plain; charset=utf-8");
    response.setBody(resultBody);
}

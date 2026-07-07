#pragma once

#include "reactornet/net/server/TcpServer.h"
#include "reactornet/http/HttpRequest.h"
#include "reactornet/http/HttpResponse.h"
#include "reactornet/net/reactor/EventLoop.h"
#include "reactornet/net/tcp/TcpConnection.h"
#include "reactornet/http/StaticFileCache.h"

#include<string>
#include<memory>
#include <functional>
#include <unordered_map>

using TcpConnectionPtr = std::shared_ptr<TcpConnection>;


class HttpServer
{
  public:

  // 定义请求处理函数的类型别名。
  // 接收一个只读的 HttpRequest 引用和一个可修改的 HttpResponse 引用。
  // 用户可以通过这种签名的函数来自定义特定路由的处理逻辑。
  using RequestHandler = std::function<void(const HttpRequest&, HttpResponse&)>;

  // 构造函数
  // loop: 事件循环指针，服务器底层事件驱动的核心
  // ip: 监听的IP地址，默认为 "0.0.0.0"（监听所有网卡）
  // port: 监听的端口号，默认为 8080
  // numThreads: IO线程池的线程数量，0 表示只在主线程运行，大于0 表示启动多个 EventLoop 线程
  // documentRoot: 网站静态文件的根目录，默认为 "./wwwroot"
  HttpServer(EventLoop* loop, std::string ip = "0.0.0.0", uint16_t port = 8080,
    int numThreads = 0, std::string documentRoot = "./wwwroot");
  
  // 默认析构函数，由于类内包含了 TcpServer 等对象的完整生命周期，默认实现即可正确释放资源
  ~HttpServer() = default;
  
  // 禁用拷贝构造和拷贝赋值，因为网络服务器包含不可复制的资源（如 Socket fd、EventLoop 等）
  HttpServer(const HttpServer&) = delete;
  HttpServer& operator=(const HttpServer&) = delete;
  
  // 禁用移动构造和移动赋值，避免服务器实例被意外转移导致生命周期管理混乱
  HttpServer(HttpServer&&) = delete;
  HttpServer& operator=(HttpServer&&) = delete;

  // 启动服务器，内部会调用 TcpServer 的 start()，开始监听端口并启动事件循环
  void start();

  private:
  
  // HTTP 请求的总分发函数，根据请求方法（GET/POST等）路由到具体的处理函数
  void handleRequest(const HttpRequest& request, HttpResponse& response);

  // 专门处理 HTTP GET 请求，通常用于获取静态文件或页面
  void handleGetRequest(const HttpRequest& request, HttpResponse& response);

  // 专门处理 HTTP POST 请求，通常用于提交表单或调用计算接口
  void handlePostRequest(const HttpRequest& request, HttpResponse& response);

  // TcpServer 的消息回调，当底层 TCP 连接接收到数据时触发。
  // 内部负责将 Buffer 中的字节流解析为 HttpRequest，然后调用 handleRequest
  void onMessage(const TcpConnectionPtr& conn, Buffer* inputBuffer);

  // TcpServer 的连接回调，当新连接建立或断开时触发。
  // 可用于管理连接状态、超时处理等
  void onConnection(TcpConnection& conn);

  // 注册 POST 请求的路由处理器。
  // 将特定的 URL 路径（如 "/api/login"）映射到对应的处理函数
  void addPostHandler(std::string path, RequestHandler handler);

  // 专门处理计算类请求的函数
  void handleCalculateRequest(const HttpRequest& request, HttpResponse& response);
  
  private:
  
  // 底层 TCP 服务器，负责底层的网络 I/O、连接管理、多线程分发
  TcpServer server_;

  // 静态文件根目录的路径，用于定位 GET 请求所需的文件
  std::string documentRoot_;

  // POST 请求路由表，存储路径与处理函数的映射关系
  std::unordered_map<std::string, RequestHandler> postHandlers_;
  
  // 静态文件缓存，用于缓存频繁访问的静态文件（如 html, js, css, 图片等），
  // 减少磁盘 I/O 次数，提高高并发下的响应速度
  StaticFileCache fileCache_;
};
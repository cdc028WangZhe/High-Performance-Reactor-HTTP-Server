# ReactorNet：基于主从 Reactor 的高性能 C++ 网络库与 HTTP Server

`ReactorNet` 是一个基于 C++17 / Linux / Epoll ET 实现的多线程网络库与 HTTP Server 项目。项目参考 Muduo 的 Reactor 设计思想，采用 `Main Reactor + Sub Reactor` 架构与 `one-loop-per-thread` 模型，将连接监听、事件分发、非阻塞 I/O、跨线程任务投递、连接生命周期管理、HTTP 协议解析、静态资源访问、POST 业务处理、LRU 缓存、连接超时管理、日志输出和守护进程启动等能力进行模块化封装。

项目既可以作为一个轻量级 C++ 网络库使用，也可以直接运行内置 HTTP Server，对外提供静态页面访问和 POST 计算接口。

---

## 目录

- [项目特性](#项目特性)
- [技术栈](#技术栈)
- [整体架构](#整体架构)
- [核心模块](#核心模块)
- [HTTP Server 功能](#http-server-功能)
- [慢请求与连接超时管理](#慢请求与连接超时管理)
- [日志与守护进程](#日志与守护进程)
- [目录结构](#目录结构)
- [构建方式](#构建方式)
- [运行方式](#运行方式)
- [接口测试](#接口测试)
- [wrk 压测结果](#wrk-压测结果)
- [压测命令](#压测命令)
- [项目亮点](#项目亮点)
- [后续优化方向](#后续优化方向)

---

## 项目特性

- 基于 `Main Reactor + Sub Reactor` 架构实现多线程事件驱动模型。
- 使用 `Epoll ET` 与非阻塞 I/O，提高高并发连接场景下的事件处理效率。
- 采用 `one-loop-per-thread` 的连接级线程绑定模型，减少跨线程锁竞争并提升缓存局部性。
- 封装 `EventLoop`、`Channel`、`EpollPoller`、`Socket`、`Acceptor`、`TcpConnection`、`TcpServer`、`Buffer` 等核心组件。
- 基于 `eventfd` 实现跨线程唤醒，结合 `runInLoop / queueInLoop` 支持线程安全任务投递。
- 实现输入 / 输出 Buffer，支持 TCP 半包、粘包处理和非阻塞发送缓冲。
- 在网络库之上实现 HTTP Server，支持静态资源访问、POST 表单处理、404 页面、路径安全校验与 HTTP pipelining。
- 基于哈希表 + 双向链表实现 LRU Cache，用于缓存热点静态资源 / 响应内容。
- 基于 `timerfd + 三级时间轮` 实现连接超时管理。
- 支持慢请求防护，包括缓冲区上限限制和 8s 请求装配定时器。
- 实现线程安全同步日志模块，支持屏幕日志、普通文件日志、按等级分类文件日志。
- 支持守护进程启动，便于服务端后台运行。
- 使用 `wrk` 完成 1000 并发压测，静态请求 QPS 达到 5.6w+，POST 业务接口 QPS 达到 4.3w+。

---

## 技术栈

- **语言标准**：C++17
- **系统平台**：Linux
- **I/O 模型**：Epoll ET、非阻塞 I/O
- **并发模型**：Main Reactor + Sub Reactor、one-loop-per-thread
- **线程通信**：eventfd、runInLoop、queueInLoop
- **定时器**：timerfd、三级时间轮
- **网络协议**：TCP、HTTP
- **缓存模块**：LRU Cache，哈希表 + 双向链表
- **日志模块**：线程安全同步日志、文件日志、分类日志
- **工程能力**：CMake、守护进程、wrk 压测

---

## 整体架构

```text
                         ┌────────────────────┐
                         │      Client        │
                         └─────────┬──────────┘
                                   │
                                   ▼
                         ┌────────────────────┐
                         │   Main Reactor     │
                         │  EventLoop + Epoll │
                         └─────────┬──────────┘
                                   │ accept
                                   ▼
                         ┌────────────────────┐
                         │      Acceptor      │
                         └─────────┬──────────┘
                                   │ new connfd
                                   ▼
                         ┌────────────────────┐
                         │     TcpServer      │
                         │  round-robin 分发  │
                         └───────┬─────┬──────┘
                                 │     │
              ┌──────────────────┘     └──────────────────┐
              ▼                                           ▼
   ┌──────────────────────┐                    ┌──────────────────────┐
   │   Sub Reactor 1      │                    │   Sub Reactor N      │
   │ EventLoop + Epoll    │                    │ EventLoop + Epoll    │
   │ TcpConnection set    │                    │ TcpConnection set    │
   └──────────┬───────────┘                    └──────────┬───────────┘
              │                                           │
              ▼                                           ▼
   ┌──────────────────────┐                    ┌──────────────────────┐
   │  HTTP Parser / Logic │                    │  HTTP Parser / Logic │
   │  Buffer / Response   │                    │  Buffer / Response   │
   └──────────────────────┘                    └──────────────────────┘
```

架构流程：

1. `Main Reactor` 只负责监听服务端 socket 上的新连接事件。
2. `Acceptor` 接收新连接，得到已连接 fd。
3. `TcpServer` 通过 round-robin 策略选择一个 `Sub Reactor`。
4. `TcpConnection` 被投递到目标 `EventLoop` 所属线程中初始化，并在该线程内完成 `Channel` 注册。
5. 后续该连接的读写事件、业务回调、发送、关闭与销毁都在所属 `Sub Reactor` 线程内串行执行。

---

## 核心模块

| 模块                  | 说明                                                         |
| --------------------- | ------------------------------------------------------------ |
| `EventLoop`           | Reactor 核心事件循环，负责 epoll_wait、事件分发、任务队列执行、eventfd 唤醒与 timerfd 定时器处理。 |
| `Channel`             | 对 fd 及其关注事件、就绪事件、读写关闭错误回调进行封装。     |
| `EpollPoller`         | 对 epoll_create / epoll_ctl / epoll_wait 进行封装，负责底层 I/O 多路复用。 |
| `Socket`              | 封装 socket、bind、listen、accept、shutdown、非阻塞、地址复用等系统调用。 |
| `Acceptor`            | 运行在 Main Reactor 中，负责监听新连接并触发连接建立回调。   |
| `TcpServer`           | 服务器管理层，负责启动监听、管理 EventLoopThreadPool、分发新连接。 |
| `TcpConnection`       | 表示一条 TCP 连接，管理连接状态、输入输出 Buffer、读写事件、发送关闭、上下文与定时器。 |
| `Buffer`              | 应用层输入 / 输出缓冲区，解决 TCP 半包、粘包和非阻塞发送不完整问题。 |
| `EventLoopThreadPool` | 管理 Sub Reactor 线程池，为新连接选择目标 EventLoop。        |
| `TimerWheel`          | 三级时间轮，用于统一管理连接超时定时器。                     |
| `HttpContext`         | HTTP 请求解析上下文，维护解析状态与当前请求对象。            |
| `HttpServer`          | 构建在 TcpServer 之上的 HTTP 服务层，负责请求分发、静态资源、POST 处理与响应构造。 |
| `LRUCache`            | 基于哈希表 + 双向链表实现的 LRU 缓存模块，用于缓存热点资源。 |
| `Log`                 | 线程安全同步日志模块，支持屏幕、文件、分类文件输出。         |
| `Daemon`              | 守护进程封装，支持后台运行。                                 |

---

## HTTP Server 功能

当前 HTTP Server 支持：

- `GET /`：访问首页，默认映射到 `wwwroot/index.html`。
- `GET /profile.html`：访问个人介绍页面。
- `GET /calculator.html`：访问计算器页面。
- `GET /static/style.css`：访问静态 CSS 资源。
- `GET /images/idol.jpg`：访问图片资源。
- `POST /calculate`：处理表单计算请求。
- `HEAD`：复用 GET 逻辑，但返回空 body。
- `404.html`：静态资源不存在时返回自定义 404 页面。

HTTP 处理能力：

- 基于 `HttpContext` 两阶段状态机完成 HTTP 增量解析：
  - 请求行 + 请求头解析。
  - 请求体解析。
- 支持 `Content-Length` 请求体读取。
- 支持 POST 表单参数解析。
- 支持 URL Decode。
- 支持路径安全校验，防止 `../` 路径穿越。
- 支持 HTTP pipelining：`onMessage` 在一次读事件中按 `parse -> handle -> reset` 流程批量处理多个完整请求。
- 单次事件最多处理 16 个完整请求，避免单连接长期占用 Reactor 线程。

---

## LRU 静态资源缓存

项目实现了基于 **哈希表 + 双向链表** 的 LRU 缓存模块，支持：

- O(1) 查询。
- O(1) 插入。
- O(1) 更新。
- O(1) 淘汰。

在 HTTP Server 中，LRU Cache 主要用于缓存热点静态资源 / 响应内容，例如：

- `index.html`
- `profile.html`
- `calculator.html`
- `404.html`
- CSS / 图片等静态资源

请求静态资源时，服务器会先查询缓存：

```text
cache hit  -> 直接构造响应
cache miss -> 读取磁盘文件 -> 写入缓存 -> 构造响应
```

这样可以降低重复访问场景下的文件读取和响应构造开销。

---

## 慢请求与连接超时管理

项目实现了两类慢请求防护与连接超时机制。

### 1. 缓冲区上限限制

HTTP 解析层设置了请求大小上限：

- 最大 Header：16KB
- 最大 Body：4MB
- 最大输入缓冲区：Header + Body

当异常连接持续发送不完整请求或超大请求时，服务器会主动返回错误并关闭连接，避免半包连接持续占用内存。

### 2. 8s 请求装配定时器

对于已经开始发送但长期拼不出完整 HTTP 请求的连接，项目通过 8s 请求装配定时器进行限制，可用于防御 Slowloris 类慢速请求。

```text
连接开始装配请求 -> 记录请求到达时间
请求完整解析成功 -> 清理装配时间戳
超过 8s 仍未形成完整请求 -> 返回错误并关闭连接
```

### 3. 60s idle 定时器

每个连接维护 60s idle 超时时间。连接活跃时刷新定时器，长时间无读写活动时主动关闭连接。

### 4. 三级时间轮

连接超时定时器由三级时间轮统一管理：

```text
秒级槽 -> 分钟级槽 -> 小时级槽
```

相比为每个连接单独维护复杂定时结构，时间轮更适合大量连接的超时管理场景。

---

## 日志与守护进程

### 日志模块

项目实现了线程安全同步日志模块，支持：

- 日志等级：`debug`、`info`、`warning`、`fatal`
- 时间戳输出
- 格式化日志输出
- 输出到屏幕
- 输出到单个日志文件
- 按日志等级输出到分类文件
- 多线程场景下基于互斥锁保证日志写入安全

日志输出方式：

```bash
--log-method screen      # 输出到终端
--log-method file        # 输出到单个日志文件
--log-method classified  # 按等级输出到 debug.txt / info.txt / warning.txt / fatal.txt
```

### 守护进程

项目支持通过 `-d` 或 `--daemon` 参数以守护进程方式运行。

守护进程模式下建议使用绝对路径配置静态资源目录和日志文件：

```bash
./build/ReactorNet \
  --daemon \
  --ip 0.0.0.0 \
  --port 8080 \
  --threads 4 \
  --root /home/wangzhe/ReactorNet/wwwroot \
  --log /home/wangzhe/ReactorNet/server.log \
  --level warning
```

查看进程：

```bash
ps -ef | grep ReactorNet | grep -v grep
ss -lntp | grep 8080
```

停止服务：

```bash
pkill ReactorNet
```

---

## 目录结构

```text
ReactorNet/
├── CMakeLists.txt
├── main.cpp
├── include/
│   └── reactornet/
│       ├── common/
│       │   ├── Daemon.h
│       │   ├── log.h
│       │   └── LRUCache.hpp
│       ├── http/
│       │   ├── HttpContext.h
│       │   ├── HttpRequest.h
│       │   ├── HttpResponse.h
│       │   ├── HttpServer.h
│       │   ├── HttpUtil.h
│       │   └── StaticFileCache.h
│       └── net/
│           ├── reactor/
│           │   ├── Channel.h
│           │   ├── EpollPoller.h
│           │   ├── EventLoop.h
│           │   ├── EventLoopThread.h
│           │   ├── EventLoopThreadPool.h
│           │   └── Poller.h
│           ├── server/
│           │   ├── Acceptor.h
│           │   └── TcpServer.h
│           ├── tcp/
│           │   ├── Buffer.h
│           │   ├── Socket.h
│           │   └── TcpConnection.h
│           └── timer/
│               └── TimerWheel.h
├── src/
│   ├── common/
│   │   ├── Daemon.cpp
│   │   └── log.cpp
│   ├── http/
│   │   ├── HttpContext.cpp
│   │   ├── HttpRequest.cpp
│   │   ├── HttpResponse.cpp
│   │   ├── HttpServer.cpp
│   │   ├── HttpUtil.cpp
│   │   └── StaticFileCache.cpp
│   └── net/
│       ├── reactor/
│       ├── server/
│       ├── tcp/
│       └── timer/
└── wwwroot/
    ├── index.html
    ├── profile.html
    ├── calculator.html
    ├── 404.html
    ├── static/
    │   └── style.css
    └── images/
        └── idol.jpg
```

---

## 构建方式

### 环境要求

- Linux
- CMake >= 3.16
- g++ 支持 C++17
- pthread

### 编译

```bash
cd ReactorNet
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

构建完成后会生成：

```text
build/ReactorNet
```

CMake 会在构建后将 `wwwroot` 复制到 `build/wwwroot`。

---

## 运行方式

### 前台调试运行

```bash
./build/ReactorNet \
  --ip 0.0.0.0 \
  --port 8080 \
  --threads 4 \
  --root ./wwwroot \
  --log-method screen \
  --level debug
```

访问：

```text
http://127.0.0.1:8080/
http://127.0.0.1:8080/profile.html
http://127.0.0.1:8080/calculator.html
```

### 文件日志运行

```bash
./build/ReactorNet \
  --ip 0.0.0.0 \
  --port 8080 \
  --threads 4 \
  --root ./wwwroot \
  --log ./server.log \
  --level warning
```

查看日志：

```bash
tail -f ./server.log
```

### 守护进程运行

```bash
./build/ReactorNet \
  --daemon \
  --ip 0.0.0.0 \
  --port 8080 \
  --threads 4 \
  --root /home/wangzhe/ReactorNet/wwwroot \
  --log /home/wangzhe/ReactorNet/server.log \
  --level warning
```

---

## 启动参数

| 参数             | 说明                                     | 默认值      |
| ---------------- | ---------------------------------------- | ----------- |
| `-d`, `--daemon` | 以守护进程方式运行                       | 关闭        |
| `--ip`           | 监听 IP                                  | `0.0.0.0`   |
| `--port`         | 监听端口                                 | `8080`      |
| `--threads`      | Sub Reactor 线程数                       | `4`         |
| `--root`         | 静态资源根目录                           | `./wwwroot` |
| `--log`          | 单文件日志路径                           | `./log.txt` |
| `--level`        | 日志等级：debug / info / warning / fatal | `info`      |
| `--log-method`   | 日志方式：screen / file / classified     | `file`      |
| `--log-dir`      | classified 模式下的日志目录              | `.`         |

---

## 接口测试

### GET 首页

```bash
curl -v http://127.0.0.1:8080/
```

### GET 个人页面

```bash
curl -v http://127.0.0.1:8080/profile.html
```

### GET 计算器页面

```bash
curl -v http://127.0.0.1:8080/calculator.html
```

### POST 计算接口

```bash
curl -v -X POST http://127.0.0.1:8080/calculate \
  -H "Content-Type: application/x-www-form-urlencoded" \
  -d "left=10&op=%2B&right=20"
```

预期返回：

```text
10.000000 + 20.000000 = 30.000000
```

---

## wrk 压测结果

压测环境：

- Ubuntu 云服务器
- 本机回环地址：`127.0.0.1:8080`
- 工具：wrk 4.1.0
- 服务器线程数：4 个 Sub Reactor 线程
- 日志等级：warning
- 测试目标：静态资源 `GET /` 与业务接口 `POST /calculate`

| 测试对象          | wrk 参数           |  总请求数 |       QPS | 平均延迟 |     P50 |     P99 | 错误情况   |
| ----------------- | ------------------ | --------: | --------: | -------: | ------: | ------: | ---------- |
| `GET /`           | `-t2 -c100 -d30s`  | 1,822,567 | 60,551.20 |   1.77ms |  1.61ms |  6.49ms | 无失败请求 |
| `GET /`           | `-t4 -c500 -d30s`  | 1,751,190 | 58,324.77 |   8.55ms |  8.34ms | 15.46ms | 无失败请求 |
| `GET /`           | `-t4 -c1000 -d30s` | 1,691,199 | 56,281.68 |  17.62ms | 17.85ms | 27.50ms | 无失败请求 |
| `POST /calculate` | `-t4 -c1000 -d30s` | 1,312,934 | 43,688.05 |  22.73ms | 22.57ms | 32.78ms | 无失败请求 |

补充测试：

| 测试对象 | wrk 参数           |  总请求数 |       QPS | 平均延迟 |     P99 | 错误情况    |
| -------- | ------------------ | --------: | --------: | -------: | ------: | ----------- |
| `GET /`  | `-t8 -c2000 -d30s` | 1,685,660 | 56,103.34 |  17.89ms | 26.98ms | connect 987 |

说明：`2000` 并发下出现少量连接建立失败，说明连接建立路径、accept 队列、系统参数或 wrk 客户端侧已经接近瓶颈；简历和项目展示中优先采用 `1000` 并发无失败请求数据。

---

## 压测命令

### 静态资源 GET /

```bash
wrk -t2 -c100 -d30s --latency http://127.0.0.1:8080/
wrk -t4 -c500 -d30s --latency http://127.0.0.1:8080/
wrk -t4 -c1000 -d30s --latency --timeout 10s http://127.0.0.1:8080/
wrk -t8 -c2000 -d30s --latency --timeout 10s http://127.0.0.1:8080/
```

### POST /calculate

创建 `post.lua`：

```lua
wrk.method = "POST"
wrk.body   = "left=10&op=%2B&right=20"
wrk.headers["Content-Type"] = "application/x-www-form-urlencoded"
```

执行压测：

```bash
wrk -t4 -c1000 -d30s --latency --timeout 10s -s post.lua http://127.0.0.1:8080/calculate
```

---

## 项目亮点

### 1. 主从 Reactor 架构

Main Reactor 只处理连接监听与 accept，Sub Reactor 负责已连接 fd 的 I/O 事件与业务回调。连接建立后绑定到固定 EventLoop 线程，减少跨线程同步开销。

### 2. 模块化网络库封装

将 fd、事件、回调、连接生命周期、服务器管理逻辑逐层解耦，形成从底层 Poller 到上层 HttpServer 的清晰分层。

### 3. 跨线程任务投递

基于 eventfd 实现跨线程唤醒，结合 `runInLoop / queueInLoop` 保证连接初始化、Channel 注册、发送、关闭与销毁等操作在所属 Reactor 线程内串行执行。

### 4. 完整的 Buffer 设计

输入 Buffer 解决 TCP 半包 / 粘包问题，输出 Buffer 解决非阻塞发送不完整问题，并支持写完成回调。

### 5. HTTP 增量解析与 pipelining

HttpContext 维护请求解析状态，支持请求头与请求体分阶段解析。onMessage 支持一次事件中处理多个完整 HTTP 请求，提高长连接场景下的处理效率。

### 6. 热点资源缓存

LRU Cache 缓存热点静态资源 / 响应内容，降低重复访问场景下的文件读取和响应构造开销。

### 7. 慢请求防护

通过缓冲区上限、8s 请求装配定时器和 60s idle 定时器限制异常连接资源占用，提高服务端稳定性。

### 8. 工程化完整度

支持 CMake 构建、日志等级控制、文件日志、分类日志、守护进程启动和 wrk 压测，具备较完整的服务端项目形态。

---

## 后续优化方向

- 将同步日志升级为异步日志，降低高并发场景下日志写入对业务线程的影响。
- 支持 HTTP keep-alive 策略配置和更完整的 Connection 头处理。
- 支持更多 HTTP 方法和更完整的状态码处理。
- 支持 MIME 类型配置化。
- 对静态资源缓存加入大小限制、过期策略和缓存命中率统计。
- 优化高并发连接建立场景下的 backlog、somaxconn、tcp_max_syn_backlog 等系统参数适配。
- 增加单元测试和异常请求测试用例。

---

## 压测结论

在 Ubuntu 云服务器本机回环环境下，ReactorNet 在 `1000` 并发连接、`30s` 持续请求测试中表现稳定：

- 静态请求 `GET /`：QPS 达到 `56,281.68`，P99 延迟 `27.50ms`，无失败请求。
- 业务接口 `POST /calculate`：QPS 达到 `43,688.05`，P99 延迟 `32.78ms`，无失败请求。

该结果说明项目在静态资源访问和轻量业务接口场景下具备较好的吞吐能力与并发处理稳定性。
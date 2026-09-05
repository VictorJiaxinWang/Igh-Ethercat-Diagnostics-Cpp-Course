# Lesson 24：让故障诊断变成人人看得懂的 Web 页面（V3.0）

## 本课目标

Lesson23 已经提供 `latest_status.json` 和 `events.jsonl`，但测试人员仍然需要理解 JSON、Slave position、故障边界和根因枚举。Lesson24 增加独立的 C++ Web 服务，把这些工程数据转成现场人员可以直接使用的页面：

- 一眼判断网络正常、异常、故障或诊断数据中断。
- 用链式拓扑图标出 Master、从站和红色故障断点。
- 用中文解释可能原因、置信度和判断依据。
- 给出编号恢复步骤，并说明怎样确认故障真正恢复。
- 查看最近的掉站、端口错误、根因和恢复事件。

本课完成项目规划中的 V3.0 Web UI，也是本系列课程的最终阶段。

## 背景知识：浏览器怎样访问 RK3588

浏览器和 RK3588 通过 TCP 建立连接。Web 服务默认在板卡的 `8080` 端口监听。浏览器发送一段 HTTP 请求：

```text
GET /api/status HTTP/1.1
Host: <RK3588-IP>:8080
```

服务返回状态行、响应头、空行和正文：

```text
HTTP/1.1 200 OK
Content-Type: application/json; charset=utf-8
Content-Length: ...
Connection: close

{"status":"HEALTHY", ...}
```

这里的职责关系是：

- **TCP socket** 负责在两台计算机之间可靠传输字节。
- **HTTP** 规定这些字节如何表示请求路径、状态码、类型和正文。
- **HTML** 定义页面的语义结构。
- **CSS** 决定颜色、布局和不同屏幕下的外观。
- **JavaScript** 每秒请求最新数据，并安全地更新页面元素。

## 为什么采用独立 Web 进程

```text
ethercat_diag_demo                ethercat_diag_web
诊断、取证、根因分析               HTTP 与页面展示
        |                                ^
        +--> latest_status.json ---------+
        +--> events.jsonl ---------------+
```

两个程序没有函数调用关系，只通过稳定文件交换数据。即使浏览器不断刷新、Web 端口被扫描或 Web 服务退出，EtherCAT 采集仍然继续。`ethercat_diag_web` 不打开 `/dev/EtherCAT0`，因此它可以使用低权限用户运行。

这体现了软件设计中的“关注点分离”：实时相关诊断、数据持久化和人机展示具有不同风险，不应捆绑在一个进程里。

## 新增 C++ 知识

### POSIX socket

`socket()` 创建 TCP socket，`bind()` 把它绑定到 IP 和端口，`listen()` 开始监听，`accept()` 得到一次客户端连接。随后用 `recv()` 读取请求、`send()` 写响应，最后 `close()`。

`HttpServer` 使用 `select()` 和 200 ms 超时等待连接。这样没有请求时不会忙等，同时可以定期检查 `SIGINT/SIGTERM` 是否要求退出。

### 部分读写

TCP 是字节流，一次 `recv()` 不保证得到完整 HTTP 请求，一次 `send()` 也不保证发完全部响应。因此实现必须循环读到 `\r\n\r\n`，并循环发送直到所有字节完成或连接失败。

### 资源上限

服务把请求头限制为 8192 字节，并给客户端 socket 设置 2 秒超时。现场工具请求很小；这些限制可以防止错误客户端长期占用单线程服务。

### 白名单路由

服务器只接受固定路径：

```text
/
/index.html
/styles.css
/app.js
/healthz
/api/status
/api/events?limit=N
```

它不会把 URL 直接拼到文件路径中，因此 `/../...` 或编码后的目录穿越不能读取板卡其他文件。

### `std::function` 停止条件

`HttpServer::run()` 接收 `std::function<bool()>`。实际程序传入读取 signal 标志的 Lambda；单元测试传入读取 `std::atomic_bool` 的 Lambda。这使服务器退出逻辑可以测试，又不会把测试代码放入生产类。

## 主要模块

| 文件 | 作用 |
| --- | --- |
| `web_options.*` | 解析监听地址、端口和数据目录 |
| `web_data_store.*` | 只读取状态和最近事件 |
| `http_types.h` | HTTP 请求与响应结构 |
| `http_router.*` | 固定路由、API 和静态资源白名单 |
| `http_server.*` | socket 生命周期、请求读取和响应发送 |
| `apps/ethercat_diag_web.cpp` | signal、对象装配和程序入口 |
| `web/index.html` | 页面语义结构 |
| `web/styles.css` | 工业诊断风格与响应式布局 |
| `web/app.js` | 状态刷新、拓扑、根因和事件渲染 |

设计细节见 [Web UI 设计](docs/LESSON24_WEB_UI_DESIGN.md)，部署操作见 [Web UI 部署](docs/WEB_UI_DEPLOYMENT.md)。

## HTTP API

| 路径 | 成功响应 | 说明 |
| --- | --- | --- |
| `/healthz` | JSON 对象 | Web 服务自身是否运行 |
| `/api/status` | `latest_status.json` | 当前诊断状态 |
| `/api/events?limit=50` | JSON 数组 | 最近事件，限制 1～200 |
| `/` | HTML | 操作人员页面 |

状态文件不存在时 `/api/status` 返回 503，事件文件尚未出现时 `/api/events` 返回空数组。这两种情况含义不同：前者表示诊断数据不可用，后者只是尚未发生事件。

## 编译与测试

```bash
cd course/lesson24

cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build
ctest --output-on-failure
cd ..
```

新增测试包括参数解析、文件读取、HTTP 路由、真实 loopback TCP、页面资源、安装布局和 systemd 单元。loopback 测试会在本机随机端口启动真实 `HttpServer`，使用真实 socket 发出请求，而不是只测试假对象。

## 不安装时直接运行

终端一启动诊断进程：

```bash
cd course/lesson24
./build/ethercat_diag_demo
```

它会在当前目录创建 `logs`。终端二启动 Web 服务：

```bash
cd course/lesson24
./build/ethercat_diag_web \
  --bind 0.0.0.0 \
  --port 8080 \
  --data-dir ./logs \
  --assets-dir ./web
```

查看板卡 IP：

```bash
hostname -I
```

在同一局域网电脑打开：

```text
http://<RK3588-IP>:8080
```

也可以先用命令验证 API：

```bash
curl http://127.0.0.1:8080/healthz
curl http://127.0.0.1:8080/api/status
curl 'http://127.0.0.1:8080/api/events?limit=10'
```

## 页面怎样判断数据过期

板卡没有 RTC 电池，重启后系统绝对时间可能错误，因此浏览器不能简单比较“浏览器当前时间减去板卡 `updated_ms`”。页面观察 `updated_ms` 是否继续变化：连续 5 秒没有推进，就显示“诊断数据已经停止更新”。这种判断不要求板卡和测试电脑时钟一致。

## 故障页面的阅读顺序

1. 看顶部颜色和结论，先确认是网络故障还是诊断数据中断。
2. 在拓扑中寻找红色 `╳`，它表示最后在线从站与第一个离线从站之间的边界。
3. 阅读“诊断结论”，注意它是明确结论还是低置信度推测。
4. 按“恢复步骤”编号操作，不要无目的反复重启全部设备。
5. 恢复后等待至少两个采样周期，确认顶部变绿、数量恢复、红色断点消失。
6. 在最近事件中确认出现恢复记录。

## systemd 部署

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
sudo cmake --install build
sudo systemctl daemon-reload
sudo systemctl enable --now igh-ethercat-diagnostics.service
sudo systemctl enable --now igh-ethercat-diagnostics-web.service
```

检查：

```bash
systemctl status igh-ethercat-diagnostics-web.service --no-pager
sudo journalctl -u igh-ethercat-diagnostics-web.service -n 50 --no-pager
ss -ltnp | grep ':8080'
```

Web 服务默认由 `nobody:nogroup` 运行，只读取 `/var/lib/igh-ethercat-diagnostics/logs`。如果 IgH 服务名称、安装前缀或运行目录不同，应同步修改两个 unit 文件。

## 安全边界

V3.0 面向受信任局域网，不内置登录和 HTTPS。不要直接把 8080 端口暴露到互联网。跨不可信网络访问时，应通过 Nginx/Caddy 反向代理增加认证和 TLS。

Web 页面只提供诊断和恢复建议，不提供“复位从站”“切换状态”“重启 Master”等写操作，避免误操作扩大故障。

## 本课完成检查

- 能解释为什么 Web 服务必须与诊断进程分离。
- 能说出 `socket/bind/listen/accept/recv/send/close` 的顺序。
- 能使用 curl 验证三个 API。
- 能从浏览器拓扑中找到红色故障边界。
- 能根据页面恢复步骤处理一次拔线并确认恢复。
- 理解局域网只读页面不等于可以安全暴露到公网。

# Lesson24：EtherCAT 故障诊断 Web UI 设计

## 1. 目标

V3.0 面向不了解 EtherCAT 内部原理的现场测试人员。使用者只需在同一局域网的浏览器中打开 RK3588 的地址，就能够回答三个问题：

1. 当前网络是否正常？
2. 故障最可能发生在哪里、原因是什么？
3. 应按什么顺序检查，恢复后如何确认？

Web UI 是只读诊断界面，不改变从站状态、不复位 Master、不执行修复命令，也不进入 PDO 实时循环。

## 2. 系统边界

V3.0 新增独立进程 `ethercat_diag_web`。诊断守护进程继续把状态写入 `latest_status.json`，把事件追加到 `events.jsonl`；Web 服务只读取这两个文件并提供 HTTP API 和静态页面。

```text
ethercat_diag_demo
      |
      +---- atomic replace ----> latest_status.json
      +---- append -----------> events.jsonl
                                      |
                                      v
                             ethercat_diag_web
                                      |
                                      v
                           Browser :8080 (read only)
```

这种隔离保证浏览器刷新、慢客户端或 Web 服务崩溃不会阻塞 EtherCAT 采集。Web 服务不链接 IgH ioctl 代码，不打开 `/dev/EtherCAT0`。

## 3. 技术选择

- C++17 与 Linux POSIX socket。
- 单线程、短连接 HTTP/1.1；每次连接只处理一个请求并主动关闭。
- HTML、CSS、原生 JavaScript，不引入 Node.js、Python 运行时或前端框架。
- 静态资源安装到 `/usr/local/share/igh-ethercat-diagnostics/web`。
- 默认监听 `0.0.0.0:8080`，可通过命令行参数覆盖。

V3.0 的请求量很低，页面每秒最多产生两个 API 请求，单线程模型足够且更便于学习与审计。服务限制请求头大小并设置 socket 超时，避免无完整请求的连接长期占用进程。

## 4. 程序接口

```text
ethercat_diag_web \
  --bind 0.0.0.0 \
  --port 8080 \
  --data-dir /var/lib/igh-ethercat-diagnostics/logs \
  --assets-dir /usr/local/share/igh-ethercat-diagnostics/web
```

参数规则：

- `--bind`：IPv4 地址，默认 `0.0.0.0`。
- `--port`：1～65535，默认 `8080`。
- `--data-dir`：只允许读取 `latest_status.json` 和 `events.jsonl`。
- `--assets-dir`：只允许访问固定的 `index.html`、`styles.css` 和 `app.js`。
- `--help`：打印用法并以 0 退出。
- 未知参数、缺少参数值或非法端口以非零状态退出。

进程响应 `SIGINT` 和 `SIGTERM`，停止监听并正常退出。

## 5. HTTP API

### `GET /healthz`

服务进程正常时返回：

```json
{"status":"ok"}
```

### `GET /api/status`

成功时原样返回合法的 `latest_status.json`，内容类型为 `application/json; charset=utf-8`。文件不存在、不可读或为空时返回 HTTP 503：

```json
{"error":"diagnostic status is unavailable"}
```

Web 服务不缓存该文件，保证每次请求读取最近一次原子替换后的完整状态。

### `GET /api/events?limit=N`

读取 `events.jsonl` 最后的 N 个完整非空行，将这些 JSON 对象包装成数组并按原顺序返回。默认 50，最小 1，最大 200。事件文件还未创建时返回空数组 `[]`；文件不可读时返回 HTTP 503。

### 静态资源

- `GET /` 和 `GET /index.html`
- `GET /styles.css`
- `GET /app.js`

其他路径返回 404，只允许 GET；其他方法返回 405。请求目标必须与白名单精确匹配，因此不能使用 `..`、URL 编码或任意路径读取板卡文件。

## 6. 页面设计

页面使用中文作为默认操作语言，保留 EtherCAT 状态码和从站名称，便于工程师进一步分析。布局适配笔记本、平板和手机。

### 顶部总状态

- `HEALTHY`：绿色“网络正常”。
- `DEGRADED`：黄色“网络异常，请关注”。
- `FAULT`：红色“网络故障，需要处理”。
- API 不可达、JSON 解析失败，或连续 5 秒观察不到 `updated_ms` 推进：灰色“诊断数据中断/过期”。该规则不比较浏览器与板卡的绝对时间，适用于没有 RTC 电池的板卡。

同时显示 Master 链路、Slave 在线数量、Master phase 和最后更新时间。浏览器不得用本机时钟推导跨重启故障持续时间。

### 拓扑图

按照 `slaves` 数组顺序展示：

```text
Master ── Slave0 ── Slave1 ── Slave2 ── Slave3
```

- 在线且无错误：绿色。
- 在线但非 OP/存在错误：黄色或红色。
- 根因边界中的 `first_lost_slave` 及下游：灰色离线节点。
- `last_alive_slave` 与 `first_lost_slave` 之间显示红色断线标志。
- Master link down 时突出显示 Master 到首个 Slave 的链路。

状态文件当前只包含仍可见从站时，前端根据根因边界补出第一个丢失节点，避免测试人员只看到“数量变少”却不知道断点位置。

### 根因与恢复指导

页面将 `root_cause.kind` 转为现场语言：

| 根因 | 页面说明 | 首要动作 |
| --- | --- | --- |
| `MASTER_LINK_FAILURE` | Master 到网络首站之间没有链路 | 检查主站网口、首段网线和 Slave0 供电 |
| `BOUNDARY_LINK_FAILURE` | 指定两个从站之间的链路中断 | 重新插接边界两端网线并检查接头 |
| `SLAVE_INTERNAL_ERROR` | 指定从站自身报告状态错误 | 检查从站供电、指示灯和 AL 状态码 |
| `LINK_QUALITY_DEGRADATION` | 链路仍工作但错误计数持续增加 | 检查屏蔽、接地、线缆质量和接头松动 |
| `UNKNOWN` | 当前证据不足 | 保存事件记录并交由工程师进一步分析 |

显示置信度百分比，但低置信度必须明确标注“推测”，不能写成确定结论。操作步骤由根因种类、故障边界和 `recommended_actions` 共同生成，先展示中文现场步骤，再保留原始建议供工程人员查看。

恢复确认区告诉测试人员：重新连接后等待至少两个采样周期；只有顶部恢复为绿色、Slave 数量恢复、故障边界消失，才能确认恢复完成。

### 最近事件

显示最近 50 条事件，按新到旧排列，使用不同图标区分故障、根因与恢复。无法识别的新事件类型以原始 JSON 摘要呈现，避免后端增加字段后页面完全失效。

## 7. 前端状态规则

- 页面加载后立即请求状态与事件，以后每秒刷新。
- 同一轮请求互不阻塞；事件请求失败不能覆盖仍然有效的当前状态。
- 页面显示“最后成功刷新时间”和连接错误原因。
- 使用 `textContent` 创建动态内容，不把从站名称、描述或事件字符串写入 `innerHTML`，避免日志内容形成脚本注入。
- 所有未知字段采用安全默认值；消费者不依赖 JSON 字段顺序。

## 8. systemd 部署

新增 `igh-ethercat-diagnostics-web.service`：

- 在 `igh-ethercat-diagnostics.service` 之后启动。
- 使用 `User=nobody`、`Group=nogroup`，只读取状态目录。
- 启用 `NoNewPrivileges=true`、`ProtectSystem=strict`、`ProtectHome=true` 和私有临时目录。
- 失败后自动重启。
- 默认开放 TCP 8080；防火墙应只允许受信任测试网段访问。

服务不提供登录和 TLS。需要跨不可信网络访问时，应放在 Nginx/Caddy 等反向代理后面，并由代理实现 HTTPS 和认证。

## 9. 故障处理

- 状态文件短暂不存在：API 返回 503，页面保留上一次成功数据并标记过期。
- 事件文件不存在：属于尚未发生事件，返回空数组。
- JSONL 最后一行不完整：忽略该行，下一次刷新重新读取。
- 静态资源缺失：返回 404，并在服务日志中记录具体路径。
- 客户端断开：结束当前响应，继续服务其他连接。
- 监听端口被占用或地址非法：启动失败并给出明确错误，由 systemd 按策略重试。

## 10. 测试与验收

实现按测试驱动顺序完成，新增测试至少覆盖：

- 命令行默认值、合法覆盖和非法参数。
- API 路由、方法限制、白名单和目录穿越拒绝。
- 状态文件成功、缺失、空文件和不可读情况。
- 事件默认/上下限、尾部截取、空文件和不完整末行。
- Content-Type、Content-Length、HTTP 状态码和连接关闭。
- 页面必须包含总状态、拓扑、根因、恢复步骤和事件区域。
- systemd 安全设置和 CMake 安装布局。
- 全部旧测试继续通过。

板卡验收步骤：

1. 启动诊断与 Web 两个 systemd 服务。
2. 在同一局域网电脑打开 `http://<RK3588地址>:8080`。
3. 正常网络显示绿色状态和完整拓扑。
4. 在不同位置拔线，页面在数秒内标出断点、根因和恢复步骤。
5. 重新连接，页面恢复绿色并在事件时间线显示恢复记录。
6. 停止诊断服务，5 秒后页面明确显示数据过期，而不是继续宣称网络正常。

## 11. 版本与课程结构

- Lesson24 从 Lesson23 复制形成独立可编译阶段。
- CMake 项目版本更新为 3.0.0。
- 课程总览扩展到 Lesson24，版本表将 V3.0 标记为完成。
- GitHub 发布目录根部更新为 Lesson24 最终工程，`course/lesson24` 保留教学版本。
- README 增加浏览器访问、端口、防火墙、systemd 和故障操作说明。

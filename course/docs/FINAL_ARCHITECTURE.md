# 最终系统架构

Lesson23 的工程按“采集—判断—取证—持久化—发布”划分职责。诊断进程只观察 IgH Master，不进入 PDO 实时链路，也不调用 `ecrt_request_master()`。

```text
/dev/EtherCAT0
      |
      v
IgH ioctl backend ----> EthercatReader ----> NetworkSnapshot
                                               |
                                               v
                                         Monitor (1 Hz)
                                               |
                    +--------------------------+-------------------------+
                    |                          |                         |
                    v                          v                         v
             EventDetector              RingBuffer              PortErrorTracker
                    |                          |                         |
                    +-------------> DiagnosisCoordinator <-------------+
                                               |
                         +---------------------+---------------------+
                         |                     |                     |
                         v                     v                     v
                 BoundaryLocator        ActiveDiagnosis       RootCauseAnalyzer
                         |                     |                     |
                         +---------------------+---------------------+
                                               |
                   +---------------------------+---------------------------+
                   |                           |                           |
                   v                           v                           v
             Blackbox JSONL            latest_status.json            events.jsonl
                                          (原子替换)                    (追加写入)
                                                |                         |
                                                +-----------+-------------+
                                                            |
                                                            v
                                                   ethercat_diag_web
                                                            |
                                                            v
                                              浏览器拓扑、根因与恢复指导
```

## 核心数据流

1. `EthercatReader` 通过可替换后端取得 Master、Slave 与 ESC 信息。生产后端直接使用 IgH ioctl，测试可注入假后端。
2. `Monitor` 每秒生成一个不可变的 `NetworkSnapshot`，其余模块只处理快照，不依赖采集细节。
3. `EventDetector` 比较相邻快照，识别掉站、状态变化和恢复；`RingBuffer` 保留故障发生前的历史。
4. `DiagnosisCoordinator` 管理一次故障 episode、Burst 采样和 Cooldown，避免同一故障反复触发昂贵的主动读取。
5. `BoundaryLocator`、`PortErrorTracker` 和 `ActiveDiagnosis` 分别提供拓扑、计数器增量和 ESC 寄存器证据。
6. `RootCauseAnalyzer` 使用可配置权重计算候选根因、置信度和人类可读解释，不把猜测伪装成事实。
7. `BlackboxWriter` 保存取证记录；`WebDataPublisher` 提供稳定的当前状态文件与事件流，供独立上层程序读取。

## 关键设计约束

- 旁路诊断：不影响运动控制实时线程。
- 依赖反转：采集、时钟和写入行为可注入，因此单元测试不依赖真实 EtherCAT 网络。
- 失败隔离：Web 数据写入失败会记录错误，但不会结束监控循环。
- 一致性：当前状态先写临时文件，再通过 `rename` 原子替换，读者不会看到半个 JSON。
- 可追溯：事件采用 JSONL 追加写入，单行损坏不会破坏整个历史文件。
- 可解释：根因输出包含证据和评分；现场数据不足时允许输出未知或低置信度。

## 目录职责

| 目录 | 职责 |
| --- | --- |
| `include/ethercat_diag/model` | 公共数据结构 |
| `include/ethercat_diag/acquisition` | IgH/shell/ioctl 采集抽象 |
| `include/ethercat_diag/detection` | 快照变化与错误增量检测 |
| `include/ethercat_diag/diagnosis` | 主动诊断、边界定位、根因分析 |
| `include/ethercat_diag/storage` | 环形历史与黑匣子 |
| `include/ethercat_diag/publishing` | 面向外部消费者的数据发布 |
| `include/ethercat_diag/web` | 只读数据访问、HTTP 路由与 socket 服务 |
| `src/...` | 对应模块实现 |
| `apps` | 守护进程和诊断探针入口 |
| `tests` | 单元、集成和部署契约测试 |
| `web` | 无框架 HTML、CSS 和 JavaScript 页面 |
| `systemd` | 诊断与 Web 两个 Linux 服务单元 |

## Web 边界

Lesson23 先稳定数据边界，Lesson24 再增加独立 HTTP 进程。Web 服务不链接 IgH、不访问设备节点，只读取 `latest_status.json` 和 `events.jsonl`。页面或 Web 服务退出不会阻塞诊断采集，未来也可以用 Prometheus exporter 或数据库消费者替换它。

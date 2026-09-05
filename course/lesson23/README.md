# Lesson 23：面向 Web 的状态与事件数据出口

这是本系列课程的最后一课。前面的课程已经完成采集、事件检测、黑匣子、主动诊断、恢复识别、systemd、ioctl、端口错误和根因分析。本课不直接引入 HTTP 框架，而是先输出两个稳定文件：

```text
logs/latest_status.json
logs/events.jsonl
```

任何 Web 服务、Python 脚本、Grafana 采集器或前端程序都可以只读这两个文件，而不必理解 IgH ioctl，也不会干扰 EtherCAT Monitor。

## 1. 学习目标

- 理解实时状态和历史事件为什么使用不同文件模型；
- 理解临时文件加原子 `rename` 的发布方式；
- 学会使用 JSON `null` 表示尚无故障或根因；
- 把故障、恢复和根因统一写入 JSONL 时间线；
- 将文件错误限制在发布边界，不让诊断进程退出；
- 理解当前活动根因和历史捕获根因的生命周期差异。

## 2. 两种数据的不同语义

### latest_status.json

它只表示最新状态。每个采样周期都整体替换，读者不需要扫描历史文件：

```text
一个文件
一份完整 JSON
永远只保留最新快照
```

### events.jsonl

它表示历史时间线，每个事件追加一行：

```text
FAULT EVENT
RECOVERY
ROOT CAUSE
```

两者不能混为一个文件。状态文件如果不断追加，Web 页面必须扫描全部历史；事件文件如果不断覆盖，又会丢失故障记录。

## 3. 数据流

```text
NetworkSnapshot --------------------------+
                                         |
FaultEvent ----------+                    v
                     |             WebDataPublisher
RecoveryEvent -------+                /          \
                     |               v            v
RootCauseReport -----+     latest_status.json  events.jsonl
```

`WebDataPublisher` 位于：

```text
include/ethercat_diag/publishing/web_data_publisher.h
src/publishing/web_data_publisher.cpp
```

它不采集 EtherCAT，也不分析根因，只负责把已经形成的领域对象发布为文件。

## 4. latest_status.json 结构

真实运行示例：

```json
{
  "updated_ms": 1788574350800,
  "status": "HEALTHY",
  "master_index": 0,
  "phase": "Idle",
  "active": false,
  "link_up": true,
  "slave_count": 2,
  "last_fault_timestamp_ms": null,
  "slaves": [
    {
      "position": 0,
      "alias": 1000,
      "relative_position": 0,
      "state": "PREOP",
      "has_error": false,
      "online": true,
      "name": "IF1100"
    }
  ],
  "root_cause": null
}
```

发生故障后，`last_fault_timestamp_ms` 保存最后故障时间，`root_cause` 嵌入 Lesson21 的完整结构化根因报告。

## 5. 健康度

状态分成三档：

### HEALTHY

Master Link UP、当前从站无离线或错误，并且没有活动根因。

### DEGRADED

出现链路质量下降，或者根因候选存在但证据尚不足以形成明确结论。

### FAULT

Master Link DOWN、当前从站报告离线/错误，或者存在明确的非质量类根因。

健康度只是面向展示的摘要。Web UI 仍应展示原始 link、Slave 状态、根因分数和证据，不能只显示一个颜色。

## 6. 为什么必须原子更新

如果直接打开 `latest_status.json` 并覆盖，Web 服务可能正好在写到一半时读取：

```text
writer: {"updated_ms":1234,"sta...
reader: 读到半个 JSON -> 解析失败
```

本课的流程是：

```text
写 latest_status.json.tmp
        |
        v
flush + close
        |
        v
rename 为 latest_status.json
```

临时文件与目标文件位于同一目录。在 Linux 同一文件系统内，`rename` 对观察者表现为旧文件或新文件，不会暴露半写状态。

如果写入或重命名失败，临时文件会被清理，方法返回 `false` 并给出错误文本。Monitor 只输出 `[WEB_DATA]` 告警，继续执行下一个采样周期。

## 7. events.jsonl

故障事件示例：

```json
{"record":"event","timestamp_ms":1000,"type":"SLAVE_LOST","slave_position":2,"port_position":-1,"old_value":1,"new_value":0,"description":"Slave 2 lost"}
```

恢复事件示例：

```json
{"record":"recovery","timestamp_ms":4000,"fault_started_ms":1000,"duration_ms":3000,"fault_slave_count":2,"recovered_slave_count":4,"recovered_slave_positions":[2,3],"description":"EtherCAT network recovered"}
```

根因记录沿用 Lesson21 的 `rootCauseReportToJson()`。这样同一时间线可以按 `record` 字段区分不同类型。

## 8. 根因生命周期

主程序维护两个根因对象：

```text
latest_root_cause -> 留给 Blackbox，恢复后仍可写入故障文件
active_root_cause -> 留给 latest_status，恢复后立即清空
```

如果只使用一个对象，恢复时会出现二选一错误：

- 清空它：Blackbox 可能丢失刚才的根因；
- 不清空：网络恢复后最新状态仍显示 FAULT。

分开保存后，历史记录与实时状态各自拥有正确生命周期。

## 9. systemd 下的文件位置

服务文件配置：

```ini
StateDirectory=igh-ethercat-diagnostics
WorkingDirectory=/var/lib/igh-ethercat-diagnostics
```

因此以 systemd 运行时，文件位于：

```text
/var/lib/igh-ethercat-diagnostics/logs/latest_status.json
/var/lib/igh-ethercat-diagnostics/logs/events.jsonl
/var/lib/igh-ethercat-diagnostics/logs/fault_*.jsonl
```

直接从课程目录运行时，文件位于当前工作目录下的 `logs/`。

## 10. 编译与测试

```bash
cd course/lesson23
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build
ctest --output-on-failure
```

只运行本课测试：

```bash
ctest -R '^web_data_publisher$' --output-on-failure
```

## 11. 运行验证

```bash
cd course/lesson23
./build/ethercat_diag_demo
```

另一个终端检查：

```bash
python3 -m json.tool logs/latest_status.json
tail -f logs/events.jsonl
```

拔线并恢复后，应看到：

1. `latest_status.json` 从 HEALTHY 变为 FAULT，再恢复为 HEALTHY；
2. `last_fault_timestamp_ms` 保留最后故障时间；
3. `events.jsonl` 依次出现故障、根因和恢复记录；
4. 原有 `fault_*.jsonl` 仍正常保存。

## 12. 测试覆盖

`test_web_data_publisher` 覆盖：

- 健康状态序列化；
- JSON 特殊字符转义；
- 根因嵌入；
- DEGRADED 和 FAULT 判定；
- 状态文件原子替换；
- 临时文件清理；
- 三类事件追加及行数；
- 不可写目录错误。

## 13. C++ 知识点

### std::filesystem

用于组合路径、创建目录、原子重命名和清理临时文件。`std::error_code` 版本不会在普通文件错误上抛异常，便于守护进程继续运行。

### RAII 文件关闭

`std::ofstream` 离开作用域会自动关闭。本课在 rename 前显式 `close()`，确保内容已经提交给文件对象。

### const 成员函数

发布方法不改变 Publisher 的目录配置，因此声明为 `const`，让对象职责更加清楚。

### 副作用边界

`makeLatestStatusJson()` 是纯函数；文件系统操作集中在 `WebDataPublisher`。序列化逻辑和文件错误可以分别测试。

## 14. 关键文件

```text
include/ethercat_diag/publishing/web_data_publisher.h
src/publishing/web_data_publisher.cpp
tests/publishing/test_web_data_publisher.cpp
apps/ethercat_diag_demo.cpp
docs/LESSON23_WEB_DATA_DESIGN.md
docs/WEB_DATA_SCHEMA.md
```

## 15. 课程完成状态

```text
V0.1 - V1.2  采集、检测、黑匣子、诊断、恢复、部署   完成
V2.0         生产路径 ioctl                           完成
V2.1         端口错误增量                            完成
V2.2         可解释根因分析与标定                     完成
Web 数据出口 latest_status/events                    完成
```

至此课程结束。HTTP 服务和浏览器页面可以作为独立项目建立在本课稳定文件接口之上，不需要再改动 EtherCAT 诊断核心。

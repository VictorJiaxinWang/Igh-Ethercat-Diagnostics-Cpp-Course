# Lesson 19：端口错误增量检测与事件集成（V2.1）

Lesson18 已经能够读取并解析 ESC `0x0300～0x0313` 的端口错误计数。本课在此基础上保存计数基线、识别新增错误、生成结构化事件，并把端口证据接入正常监控、黑匣子和故障后的主动诊断。完成本课后，版本 V2.1 Port Error 功能闭环完成。

## 1. 学习目标

完成本课后，应当能够理解：

- 为什么累计计数器必须通过前后比较才能判断新故障；
- 如何处理首次采样、计数不变、增长、饱和以及硬件复位；
- 如何使用轮询分摊限制诊断程序对 EtherCAT 总线的压力；
- 如何将硬件读取、状态跟踪和事件输出划分成独立模块；
- 如何让端口错误事件复用现有 FaultEvent、Blackbox 和主动诊断链路；
- `std::unordered_map`、`std::function`、`std::optional` 在工程中的实际用途。

## 2. 为什么不能看到非零值就报警

ESC 端口计数器是累计值。例如程序启动时读到：

```text
Port 0: lost_link=3
```

它只能说明 Port 0 在过去发生过三次链路丢失。如果接下来每次读取仍为 3，就没有新故障。若程序简单地判断 `value != 0`，便会每秒重复报警。

正确方法是保存基线：

```text
第一次：3  -> 建立基线，不报警
第二次：3  -> 没有变化
第三次：4  -> 从 3 增长到 4，生成一次事件
第四次：4  -> 没有变化
```

本课记录事件的 `old_value` 和 `new_value`，后续可以计算：

```text
delta = new_value - old_value
```

## 3. 饱和与复位语义

这些 8 位计数器通常在 `255` 饱和，而不是从 `255` 回绕到 `0`：

- `254 -> 255`：发生了新增错误，生成事件；
- `255 -> 255`：计数已经饱和，不重复报警；
- `20 -> 0`：不能解释成整数回绕，应认为 ESC 重启、掉电或计数器被清除。

如果同一 ESC 的任一计数器下降，`PortErrorTracker` 会重新建立该从站的整份基线，并且本轮不生成事件。整份重建比只重建一个字段安全，因为 ESC 复位通常同时影响一组寄存器。

如果同一位置的从站名称发生变化，也按设备被替换处理，重新建立基线，避免将两台设备的累计值直接比较。

## 4. 整体数据流

```text
每秒 NetworkSnapshot
        |
        v
PortErrorMonitor
  选择一个在线从站
        |
        v
PortErrorReader
  ioctl 读取 0x0300～0x0313
        |
        v
PortErrorTracker
  基线比较与复位判断
        |
        v
FaultEvent
        |
        +-- 控制台 [EVENT]
        +-- Blackbox 触发与 JSONL 保存

Slave Lost
        |
        v
BoundaryLocator
        |
        v
ActiveDiagnosis
        +-- DL Status
        +-- AL Status / AL Status Code
        +-- 边界从站 Port Error Counters
```

## 5. 模块职责

### PortErrorReader

文件：

```text
include/ethercat_diag/esc/port_error_reader.h
src/esc/port_error_reader.cpp
```

它组合 Lesson18 的 `readBlock()` 与 `decodePortErrorCounters()`，向上层提供一个简单接口：

```cpp
PortErrorReadResult read(int master_index, int slave_position);
```

上层不再关心地址、长度和字节偏移。

### PortErrorTracker

文件：

```text
include/ethercat_diag/detection/port_error_tracker.h
src/detection/port_error_tracker.cpp
```

Tracker 是纯状态逻辑，不访问硬件。它使用：

```cpp
std::unordered_map<int, Baseline>
```

按 `slave_position` 保存各从站基线。哈希表适合通过从站位置快速查找状态；`Baseline` 同时保存从站名称，用于识别同一位置上的设备更换。

### PortErrorMonitor

文件：

```text
include/ethercat_diag/monitoring/port_error_monitor.h
src/monitoring/port_error_monitor.cpp
```

它负责轮询调度，每个 1 Hz 主循环只读取一个在线从站。若有 N 个在线从站，每个从站约每 N 秒采样一次。

因为硬件计数是累计值，分摊采样不会因两次读取之间隔了几秒而漏掉普通增长；它避免了从站数量增加时，每秒 ioctl 数量线性暴涨。读取失败后游标仍继续前进，防止一个异常从站长期阻塞其他从站的检测。

### ActiveDiagnosis

掉站事件发生时不等待轮询。`ActiveDiagnosis` 立即读取 `BoundaryLocator` 给出的最后在线从站，同时收集基础 ESC 状态和端口错误计数。这条 Burst 路径用于保留最接近故障时刻的边界证据。

## 6. 新增事件类型

```text
PORT_INVALID_FRAME_INCREASED
PORT_RX_ERROR_INCREASED
PORT_FORWARDED_RX_ERROR_INCREASED
PORT_LOST_LINK_INCREASED
```

`FaultEvent` 新增 `port_position` 字段。普通 Master/Slave 事件保持 `-1`，端口事件保存 `0～3`。事件示例：

```text
[EVENT] timestamp=... type=PORT_LOST_LINK_INCREASED \
slave=3 port=0 old=1 new=2 \
description="Slave 3 port 0 lost link counter increased"
```

端口位置也会写入黑匣子 JSONL：

```json
{"record":"event","type":"PORT_LOST_LINK_INCREASED","slave_position":3,"port_position":0,"old_value":1,"new_value":2}
```

## 7. 错误处理

- 没有在线从站：本周期不读取，也不报错。
- ioctl 读取失败：输出限频警告，不停止主监控。
- 读取失败不会修改该从站基线。
- 读取成功但计数没有变化：不生成事件。
- 主动诊断中的端口读取失败：保留 DL/AL 成功结果，整体显示为 `partial`。
- 后台轮询和故障 Burst 都只读取寄存器，不会清零计数器。

## 8. 编译与测试

```bash
cd course/lesson19
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build
ctest --output-on-failure
```

新增测试重点覆盖：

- Reader 是否使用正确地址和 20 字节长度；
- 第一次采样只建立基线；
- 四类计数增长是否产生正确事件；
- 不变值和 `255` 饱和值是否避免重复报警；
- 任一计数下降是否触发整份基线重建；
- 从站身份变化是否重新建基线；
- 在线从站是否按顺序轮询；
- 读取失败是否继续轮询下一从站；
- 主动诊断是否读取最后在线从站的端口计数；
- 黑匣子是否保存事件类型与端口号。

## 9. 真实板端测试

先启动前台程序：

```bash
cd course/lesson19
./build/ethercat_diag_demo
```

等待至少一个完整轮询周期。当前有四个从站，因此建议等待 5 秒，让四个从站都建立初始基线。

随后执行一次拔线和恢复：

1. 拔掉目标链路；
2. 观察 `SLAVE_LOST`、故障边界和 `[ACTIVE_DIAG]`；
3. 重新连接网线；
4. 等待从站恢复和下一轮端口采样；
5. 观察 `PORT_LOST_LINK_INCREASED`，确认 `old`、`new` 与 `port`；
6. 保持网络稳定，确认相同计数不会重复报警。

也可以使用探针查看累计值：

```bash
./build/esc_diagnostic_probe 0 3
```

## 10. 本课涉及的 C++ 知识

- `std::unordered_map`：为多个从站保存独立基线。
- `std::function`：注入硬件读取函数，使 Monitor 能用假数据测试。
- `std::optional`：表示主动诊断可能没有执行端口读取。
- `std::vector::insert`：把拓扑事件和端口事件合并进同一事件流。
- 对象内部状态：Tracker 和 Monitor 必须跨多个周期存储基线与轮询位置。
- 组合：Reader 组合底层 ioctl 与纯 Decoder，而不是让主程序理解寄存器细节。

## 11. 建议练习

1. 阅读 Tracker 测试，画出 `3 -> 3 -> 4 -> 4` 的状态变化。
2. 把测试中的 `254 -> 255` 改成 `255 -> 0`，解释为什么不应产生增长事件。
3. 构造三个在线从站，验证读取顺序始终是 `0,1,2,0`。
4. 注释掉设备名称比较，思考更换同位置从站时可能产生什么误报。
5. 在真实拔线测试中记录拓扑事件、主动诊断和端口事件发生的先后顺序。

## 12. 当前版本进度

```text
V2.0 ioctl      完成：生产路径去除 shell
V2.1 Port Error 完成：读取、基线、增量、事件、黑匣子、故障 Burst
V2.2 Root Cause 下一阶段：综合拓扑、端口计数、DL/AL 状态推断根因
```

下一课将进入 V2.2 的第一部分：定义可解释的故障证据模型，而不是直接堆叠 `if/else` 给出不可追溯的结论。

## 13. 参考资料

- Beckhoff, *EtherCAT Slave Controller Register Description*, `0x0300～0x0313`
- Beckhoff, *EtherCAT Slave Controller Technology*
- IgH EtherCAT Master 1.6.3 ioctl ABI headers

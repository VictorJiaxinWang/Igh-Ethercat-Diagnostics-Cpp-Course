# Lesson 20：构建可解释的根因证据层

本课进入 V2.2 Root Cause 的第一阶段。Lesson19 已经能检测拓扑变化、端口错误增量并在故障边界执行主动寄存器读取，但这些信息仍分散在 `NetworkSnapshot`、`FaultEvent` 和 `DiagResult` 中。本课把它们转换成统一、强类型、可追溯的 `DiagnosisEvidence`，为下一课的评分规则提供稳定输入。

本课不输出“网线故障”等根因结论。先把事实表示正确，再进行推断，是诊断软件最重要的设计原则之一。

## 1. 学习目标

完成本课后，应当能够理解：

- 事实、证据和根因结论之间的区别；
- 为什么缺失数据不能被当成正常数据；
- 如何使用 `std::optional` 表示“可能没有采集到”；
- 如何将不同模块的数据转换成统一领域模型；
- 为什么累计计数值和计数增量必须分开保存；
- 如何用 10 秒滑动窗口关联不在同一采样周期出现的证据；
- 如何根据故障边界过滤无关 Slave/Port 信息。

## 2. 事实不等于结论

下面都是事实：

```text
Master Link = UP
Slave 3 丢失
Slave 2 Port 0 Lost Link 从 1 增长到 2
Slave 2 AL Status Code = 0x001B
```

下面才是推断：

```text
疑似 Slave2 到 Slave3 之间的物理链路故障
```

如果读取 AL Status Code 失败，事实应表示成“不可用”，不能自动写成 `0x0000`。否则根因分析器会误以为从站明确报告“无错误”。

因此本课的数据模型大量使用 `std::optional<T>`：

```cpp
std::optional<std::uint16_t> status_code;
```

三种状态可以被清楚区分：

```text
nullopt  -> 没有读到
0x0000   -> 成功读取，并且状态码为 No Error
0x001B   -> 成功读取，并且存在具体错误码
```

## 3. 整体结构

```text
NetworkSnapshot ─┐
FaultEvent ──────┼──> EvidenceBuilder ──> DiagnosisEvidence
DiagResult ──────┘                              |
                                                v
                                      EvidenceWindow (10 s)
                                                |
                                                v
                                  Lesson21 RootCauseAnalyzer
```

`EvidenceBuilder` 只负责格式转换；`EvidenceWindow` 只负责保存、淘汰和过滤。两个对象都不访问 EtherCAT 设备，因此可以完全使用人工数据进行单元测试。

## 4. DiagnosisEvidence 数据模型

主要类型位于：

```text
include/ethercat_diag/root_cause/diagnosis_evidence.h
```

### MasterLinkEvidence

表示当前快照是否明确观察到 Master Link UP/DOWN。只要 `NetworkSnapshot` 读取成功，该字段就有值。

### BoundaryEvidence

保存：

```text
last_alive_slave
first_lost_slave
```

例如 `{2, 3}` 表示故障边界位于 Slave2 与 Slave3 之间。

### SlaveLossEvidence

从 `SLAVE_LOST` 事件产生，记录丢失从站的位置。

### PortErrorEvidence

只从四种 `PORT_*_INCREASED` 事件产生：

```text
INVALID_FRAME
RX_ERROR
FORWARDED_RX_ERROR
LOST_LINK
```

每条证据保存：

```text
Slave、Port、old_value、new_value、delta
```

只有 `new_value > old_value` 才是合法增量证据。错误或伪造的事件会被拒绝，并写入 `collection_errors`。

### SlaveStateEvidence

保存快照中每个从站的 AL 状态、`has_error` 和 `online`。这里既保存异常从站，也保存明确观察到的正常从站，因为 Lesson21 需要区分“明确正常”和“没有数据”。

### AlEvidence

从主动诊断样本生成。AL Status 与 AL Status Code 独立使用 optional，所以其中一个读取失败时，另一个成功值仍然可以保留。

### PortCounterSnapshotEvidence

主动诊断读取到的端口累计值作为现场背景保存。它与 `PortErrorEvidence` 不同：

```text
port_snapshot -> 某一时刻的累计原始值
port_errors   -> 已确认发生增长的增量证据
```

原始值即使非零，也不会被 EvidenceBuilder 转换成增长事实。

## 5. EvidenceBuilder

文件：

```text
include/ethercat_diag/root_cause/evidence_builder.h
src/root_cause/evidence_builder.cpp
```

接口：

```cpp
DiagnosisEvidence build(
    const NetworkSnapshot& snapshot,
    const std::vector<FaultEvent>& events,
    const std::optional<DiagResult>& diagnosis) const;
```

数据映射过程：

1. 从快照提取时间、Master Link 和所有从站状态；
2. 从事件提取 Slave Lost 与端口计数增量；
3. 从主动诊断提取边界、AL 状态、AL Status Code 和端口累计快照；
4. 将失败的寄存器读取转换成 `collection_errors`；
5. 不执行任何根因判断和权重计算。

这是典型的 Adapter/Builder：将现有对象转换成根因分析领域能够稳定使用的输入。

## 6. EvidenceWindow

文件：

```text
include/ethercat_diag/root_cause/evidence_window.h
src/root_cause/evidence_window.cpp
```

默认保留最近 10000 ms：

```cpp
EvidenceWindow window(10000U);
window.push(evidence);
```

假设最新时间为 11000 ms：

```text
timestamp = 1000   保留，正好位于 10 秒下界
timestamp = 999    淘汰，已经超过 10 秒
```

窗口使用 `std::deque`，因为它适合在尾部追加新证据，并从头部高效删除最旧证据。

### 为什么处理时间倒退

当前 RK3588 没有 RTC 电池，重启或手动校时可能使时间戳倒退。如果新时间小于窗口中最后一帧，继续用减法比较可能产生错误，甚至将旧证据保留很久。

本课采用保守策略：

```text
时间倒退 -> 清空旧窗口 -> 以当前证据重新开始
```

这会丢弃少量上下文，但不会把错误时间段的证据关联到新故障。

## 7. 故障边界过滤

调用：

```cpp
window.relatedToBoundary({2, 3});
```

返回结果遵循：

- Master Link 是全局证据，始终保留；
- Slave2 是最后在线边界从站，保留；
- Slave3 及其下游从站保留；
- Slave0、Slave1 的 Slave/Port/AL 证据过滤掉；
- 不同坐标的故障边界不参与当前边界分析；
- 采集错误继续保留，提醒分析器数据可能不完整。

过滤后仍保留每一帧的时间戳，Lesson21 可以说明证据发生的先后顺序。

## 8. 本课涉及的 C++ 知识

### enum class

`PortErrorEvidenceKind` 使用强类型枚举，避免把普通整数或其他枚举错误地当成端口错误类型。

### std::optional

表示成功采集的值可能不存在，比使用 `0`、`-1` 等魔法值更安全。

### std::deque

适合滑动时间窗口的头删尾增操作。

### 模板与 Lambda

`EvidenceWindow` 中不同证据容器都需要按 `slave_position` 过滤。`removeUnrelated()` 使用模板复用删除算法，再通过 Lambda 告诉它如何从不同类型中取得从站位置。

### 组合而不是继承

EvidenceBuilder 读取已有对象，EvidenceWindow 保存 Builder 的结果。它们通过明确的数据结构组合，不需要建立复杂继承体系。

## 9. 编译与测试

```bash
cd course/lesson20
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build
ctest --output-on-failure
```

本课新增测试：

```text
evidence_builder
evidence_window
```

重点覆盖：

- 四类端口事件映射和人工计算的 delta；
- 累计快照与增量证据隔离；
- AL 部分读取失败仍保留成功字段；
- collection_errors；
- 10 秒包含边界与过期淘汰；
- 时间倒退清空；
- 故障边界的 Slave/Port/AL 过滤。

## 10. 关键文件

```text
include/ethercat_diag/root_cause/diagnosis_evidence.h
include/ethercat_diag/root_cause/evidence_builder.h
include/ethercat_diag/root_cause/evidence_window.h
src/root_cause/evidence_builder.cpp
src/root_cause/evidence_window.cpp
tests/root_cause/test_evidence_builder.cpp
tests/root_cause/test_evidence_window.cpp
docs/LESSON20_EVIDENCE_DESIGN.md
```

## 11. 建议练习

1. 将 AL Status 读取结果设为失败、Status Code 设为成功，确认二者不会互相覆盖。
2. 构造 `old_value=7, new_value=7` 的 Port Event，观察它为什么进入采集错误而不是增量证据。
3. 向窗口依次放入 `1000、11000、11001` 三个时间戳，画出每次保留的内容。
4. 使用边界 `{2,3}`，构造 Slave1、Slave2、Slave3 的端口证据，验证过滤结果。
5. 阅读 `removeUnrelated()`，解释模板参数和 Lambda 各自解决了什么问题。

## 12. 当前进度

```text
V2.0 ioctl                 完成
V2.1 Port Error            完成
V2.2 Evidence Model        Lesson20 完成
V2.2 Root Cause Analyzer   Lesson21 待实现
```

Lesson21 将在本课证据层之上实现五类加权规则、候选排序、冲突降级、检查建议、控制台报告和 Blackbox JSONL，完成 V2.2。

# Lesson 21：可解释的 EtherCAT 根因分析

本课完成版本 V2.2。Lesson20 已经把 Master、Slave、故障边界、端口计数增量和主动 ESC 读取统一成 `DiagnosisEvidence`；本课在这些事实之上完成确定性的根因评分、置信度计算、处理建议、控制台报告以及 Blackbox JSONL 落盘。

这里的“根因”是基于现有观测证据给出的工程判断，不等同于绝对真相。因此程序同时输出支持证据、矛盾证据和是否足以得出明确结论，避免只有一句无法解释的告警。

## 1. 学习目标

完成本课后，应当能够理解：

- 如何把诊断经验表示成可测试的加权规则；
- 为什么事实采集和根因推断必须分层；
- 如何处理多个候选根因互相竞争；
- 分数、置信度和 `conclusive` 分别表示什么；
- 为什么 `UNKNOWN` 是必要且正确的诊断结果；
- 如何把同一份报告同时输出到终端和 JSONL；
- 如何将根因分析接入现有 1 Hz Monitor，而不访问 shell。

## 2. 完整数据流

```text
IoctlSnapshotReader
        |
        v
NetworkSnapshot -----> EventDetector / PortErrorMonitor
        |                         |
        |                         v
        |                    FaultEvent
        |                         |
        +----------+--------------+
                   |
                   v
        DiagnosisCoordinator
                   |
                   v
              DiagResult
                   |
                   v
          EvidenceBuilder
                   |
                   v
          DiagnosisEvidence
                   |
                   v
       EvidenceWindow (10 seconds)
                   |
                   v
          RootCauseAnalyzer
                   |
                   v
          RootCauseReport
             /           \
            v             v
       console       Blackbox JSONL
```

`RootCauseAnalyzer` 不读取硬件、不执行 ioctl，也不写文件。它只接收证据并返回报告，所以可以用人工构造的数据完成全部单元测试。

## 3. 五类根因

### MASTER_LINK_FAILURE

Master 物理链路为 DOWN。重点检查主站网口、Master 到 Slave0 的网线以及 IgH 设备绑定。

### BOUNDARY_LINK_FAILURE

Master 链路仍为 UP，但某个故障边界之后的从站丢失，尤其是边界端口的 Lost Link 计数发生增长。重点检查边界两端的连接器、网线和首个丢失从站的供电。

### SLAVE_INTERNAL_ERROR

从站 AL Error 位、非零 AL Status Code 或快照中的 `has_error` 提供了明确的从站内部异常证据。重点结合设备手册解释状态码，并检查应用、看门狗和同步配置。

### LINK_QUALITY_DEGRADATION

Invalid Frame、RX Error 或 Forwarded RX Error 等端口计数持续增加，但尚未形成明显掉站。重点检查屏蔽、接地、连接器和线缆质量。

### UNKNOWN

证据不足、候选冲突严重或没有观察到故障事实。`UNKNOWN` 不是程序失败，而是程序拒绝在证据不足时伪造确定结论。

## 4. 报告数据结构

主要类型位于：

```text
include/ethercat_diag/root_cause/root_cause_report.h
```

`RootCauseCandidate` 保存一个候选根因：

```cpp
RootCauseKind kind;
int score;
std::vector<std::string> supporting_evidence;
std::vector<std::string> contradicting_evidence;
std::vector<std::string> recommended_actions;
```

`RootCauseReport` 保存最终报告：

```cpp
timestamp_ms
boundary
primary
candidates
confidence
conclusive
collection_errors
```

其中 `primary` 是排名第一的候选；`candidates` 保留全部候选及排序，便于读者知道第二名是什么，而不是只看到最终标签。

## 5. 评分规则

规则采用 C++ 代码中的固定权重，具有三个优点：执行快、容易测试、现场结果可复现。

主要正向权重如下：

| 证据 | 候选根因 | 分数 |
| --- | --- | ---: |
| 最新 Master Link DOWN | Master 链路故障 | +100 |
| 存在掉站 | Master 链路故障 | +10 |
| 已定位故障边界 | 边界链路故障 | +10 |
| 每个丢失从站 | 边界链路故障 | +35 |
| Master Link 保持 UP | 边界链路故障 | +15 |
| 边界端口 Lost Link 增量 | 边界链路故障 | 最高 +60 |
| 边界端口其他错误增量 | 边界链路故障 | 最高 +20 |
| 非零 AL Status Code | 从站内部错误 | +70 |
| AL Error 位为 1 | 从站内部错误 | +40 |
| Slave `has_error` | 从站内部错误 | +35 |
| Invalid/RX/Forwarded 错误增量 | 链路质量下降 | 每类最高 +30 |
| 有端口错误且没有掉站 | 链路质量下降 | +15 |

主要矛盾权重如下：

| 证据 | 被削弱的候选 | 扣分 |
| --- | --- | ---: |
| 最新 Master Link UP | Master 链路故障 | -80 |
| Master Link DOWN | 边界链路故障 | -60 |
| Master Link DOWN | 从站内部错误 | -25 |
| AL Status Code 为 0 | 从站内部错误 | -15 |
| AL Error 位为 0 | 从站内部错误 | -10 |
| 已经发生掉站 | 单纯链路质量下降 | -10 |

所有候选最终分数不低于 0。相同分数使用固定枚举优先级排序，确保同一组输入始终产生相同输出。

## 6. 两遍分析与跨周期关联

端口计数可能先增长，主动诊断在后续周期才定位出故障边界。如果一边遍历一边评分，较早的端口证据不知道较晚的边界，会被漏掉。

因此分析器使用两遍处理：

1. 第一遍收集最新 Master 状态、最新边界、最新 AL 状态、丢失从站和采集错误；
2. 第二遍使用已经确定的边界，对整个 10 秒窗口内的端口增量评分。

这也是 Lesson20 建立 `EvidenceWindow` 的主要价值：相关事实不要求出现在同一个 1 Hz 采样周期。

## 7. 置信度与明确结论

置信度按正分候选之间的相对占比计算：

```text
confidence = 第一名分数 / 所有非 UNKNOWN 正分之和
```

只有同时满足下列条件才设置 `conclusive=yes`：

- 第一名不是 `UNKNOWN`；
- 第一名分数至少为 60；
- 第一名领先第二名至少 15 分；
- 置信度至少为 0.55。

例如从站 AL Status Code 指向内部错误，但掉站和边界证据同时强烈指向网线故障时，两类分数可能非常接近。程序仍会给出第一名，但 `conclusive=no`，提示维护人员继续收集证据。

## 8. 控制台输出

典型报告形式：

```text
[ROOT_CAUSE] timestamp=... kind=BOUNDARY_LINK_FAILURE score=120 confidence=0.96 conclusive=yes boundary=Slave1<->Slave2
supporting evidence:
  - Master link remains UP
  - Fault boundary is Slave1<->Slave2
  - Slave2 is lost
  - Slave1 Port0 lost-link counter increased by 1
recommended actions:
  - Inspect and reseat the cable at the reported boundary
candidate scores:
  - BOUNDARY_LINK_FAILURE=120
  - LINK_QUALITY_DEGRADATION=0
  ...
```

报告不仅告诉读者“是什么”，还说明“为什么”和“接下来检查什么”。

## 9. Blackbox JSONL

Blackbox 原有快照和触发事件写完后，程序调用：

```cpp
appendRootCauseReportJsonl(file_path, report);
```

追加一条独立 JSON 记录：

```json
{"record":"root_cause","timestamp_ms":1234,"kind":"BOUNDARY_LINK_FAILURE","score":90,"confidence":0.750,"conclusive":true,"boundary":{"last_alive_slave":1,"first_lost_slave":2},"supporting_evidence":["..."],"contradicting_evidence":[],"recommended_actions":["..."],"candidates":[{"kind":"BOUNDARY_LINK_FAILURE","score":90}],"collection_errors":[]}
```

采用追加函数而不是让 `Blackbox` 类理解根因对象，可以保持职责边界：

- `Blackbox` 保存网络快照和触发事件；
- Formatter 负责根因报告的 JSON 表示；
- 主程序负责安排二者的写入顺序。

## 10. 运行时接入

主程序新增四个长期对象：

```cpp
EvidenceBuilder evidence_builder;
EvidenceWindow evidence_window(10000U);
RootCauseAnalyzer root_cause_analyzer;
std::optional<RootCauseReport> latest_root_cause;
```

每次成功获得快照后都会构建并保存证据。除 `MASTER_LINK_UP` 外的故障事件会触发重新分析；若当前证据包含边界，则先调用 `relatedToBoundary()` 排除无关从站。最新报告在 Blackbox 完成故障后记录时追加到同一个 JSONL 文件。

整个生产路径仍然是 ioctl：

```text
ethercat_diag_demo -> IoctlSnapshotReader / IoctlEscRegisterReader
```

shell 后端只用于迁移期对照测试，没有链接进生产程序。

## 11. 本课涉及的 C++ 知识

### enum class

`RootCauseKind` 是强类型枚举，不能误当成整数或其他枚举使用。

### 值对象

候选和报告只保存数据，没有隐藏设备操作。按值返回让所有权简单清楚，也方便测试。

### std::optional

没有定位出故障边界时，`boundary` 为 `std::nullopt`，而不是使用一组容易误解的魔法数字。

### std::stable_sort

候选首先按分数降序排列；分数相同再按固定优先级决定顺序。稳定、确定的结果对于自动测试和现场复盘都很重要。

### std::set 与 std::map

- `set` 对丢失从站和采集错误去重；
- `map` 为每个从站保留窗口中最新的状态。

### 纯计算对象

Analyzer 不依赖设备、文件和全局变量。这种设计称为把副作用留在边界，把业务判断写成纯计算，单元测试会非常直接。

## 12. 编译与测试

```bash
cd course/lesson21
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build
ctest --output-on-failure
```

只运行本课新增测试：

```bash
ctest -R '^root_cause_(analyzer|formatter)$' --output-on-failure
```

运行守护进程演示：

```bash
cd course/lesson21
./build/ethercat_diag_demo
```

## 13. 真实验证建议

### Master 侧拔线

预期第一候选为 `MASTER_LINK_FAILURE`，支持证据包含 `Master link is DOWN`。

### 中间链路拔线

预期定位 `SlaveN<->SlaveN+1`，若边界端口 Lost Link 同时增长，第一候选应为 `BOUNDARY_LINK_FAILURE`。

### 只制造干扰但不掉站

若 RX/Invalid/Forwarded 计数增长，预期为 `LINK_QUALITY_DEGRADATION`，少量证据可能显示 `conclusive=no`。

### 从站主动进入错误状态

若读取到非零 AL Status Code 或 AL Error 位，预期 `SLAVE_INTERNAL_ERROR` 得分明显增加。

测试时同时检查：控制台 `[ROOT_CAUSE]`、候选分数、Blackbox 最后一条 `root_cause` 记录以及 `collection_errors`。

## 14. 关键文件

```text
include/ethercat_diag/root_cause/root_cause_report.h
include/ethercat_diag/root_cause/root_cause_analyzer.h
include/ethercat_diag/root_cause/root_cause_formatter.h
src/root_cause/root_cause_analyzer.cpp
src/root_cause/root_cause_formatter.cpp
tests/root_cause/test_root_cause_analyzer.cpp
tests/root_cause/test_root_cause_formatter.cpp
apps/ethercat_diag_demo.cpp
docs/LESSON21_ROOT_CAUSE_DESIGN.md
docs/LESSON21_IMPLEMENTATION_PLAN.md
```

## 15. 当前版本进度

```text
V2.0 ioctl                 完成
V2.1 Port Error            完成
V2.2 Evidence Model        Lesson20 完成
V2.2 Root Cause Analyzer   Lesson21 完成
```

下一阶段可以先进行 V2.2 真实故障矩阵标定：记录不同线缆、端口、掉站和 AL 错误的现场结果，再根据数据调整权重。之后再进入 V3.0 Web UI，避免界面建立在未经现场验证的规则之上。

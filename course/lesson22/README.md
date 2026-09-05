# Lesson 22：根因规则标定与故障矩阵

Lesson21 完成了 V2.2 根因分析器，但固定权重只是第一组工程经验值。不同 EtherCAT 拓扑、ESC 芯片、布线和现场干扰可能产生不同的计数特征。本课把“算法流程”和“规则参数”分开，并用故障矩阵批量验证一组带有预期答案的诊断场景。

本课不改变生产程序默认行为。默认权重与 Lesson21 完全一致，只有显式传入另一组 `RootCauseRuleWeights` 时才使用新参数。

## 1. 为什么需要标定

一条规则在四从站实验台上有效，不代表它在十五从站设备上一定具有同样区分度。例如：

- 某类 ESC 在正常插拔时 Lost Link 增量明显；
- 某些从站掉电前来不及返回 AL Status Code；
- 电磁干扰可能同时增加 RX Error 和 Invalid Frame；
- Master 侧断链与 Slave0 掉电可能产生相近的掉站结果。

因此权重不能只凭感觉不断修改。正确过程是：

```text
定义场景与预期根因
        |
        v
采集真实证据
        |
        v
批量运行故障矩阵
        |
        v
查看误判和不确定案例
        |
        v
一次只调整一组权重
        |
        v
重新运行全部案例与回归测试
```

## 2. 学习目标

- 理解配置数据和算法代码分离的价值；
- 学会使用构造函数注入一组规则参数；
- 理解参数合法性检查为什么应发生在对象创建时；
- 使用表驱动测试批量验证诊断场景；
- 区分“第一候选正确”和“结论足够明确”；
- 使用准确率发现权重调整引入的回归。

## 3. RootCauseRuleWeights

权重结构位于：

```text
include/ethercat_diag/root_cause/root_cause_analyzer.h
```

它按诊断领域分成四组：

```text
Master link rules
Boundary link rules
Slave internal rules
Link quality rules
```

另外还有三个明确结论阈值：

```cpp
int conclusive_min_score{60};
int conclusive_min_lead{15};
double conclusive_min_confidence{0.55};
```

默认使用：

```cpp
RootCauseAnalyzer analyzer;
```

实验性调整使用：

```cpp
RootCauseRuleWeights weights;
weights.al_status_code_error = 80;
weights.conclusive_min_confidence = 0.60;

RootCauseAnalyzer analyzer(weights);
```

所有整数权重必须非负，置信度阈值必须位于 `[0, 1]`。非法参数会在构造函数中抛出 `std::invalid_argument`，避免守护进程运行很久以后才表现异常。

某条权重设置为 0 表示彻底禁用该条事实：它既不加分，也不会留下零分支持项去触发附加规则。

## 4. 依赖注入

Lesson21 中分析器直接使用代码字面量，例如：

```cpp
support(master, 100, "Master link is DOWN");
```

本课改为：

```cpp
support(
    master,
    weights_.master_link_down,
    "Master link is DOWN");
```

`RootCauseAnalyzer` 仍然决定规则怎样组合，而 `RootCauseRuleWeights` 决定每条规则影响多大。这是构造函数依赖注入：调用者在对象创建时提供依赖，分析器内部不读取全局变量或配置文件。

这样做的好处是不同权重可以在同一测试进程中并行比较，并且不会污染其他测试。

## 5. 故障矩阵模型

主要类型位于：

```text
include/ethercat_diag/root_cause/root_cause_calibration.h
```

一个案例包含：

```cpp
struct FaultMatrixCase
{
    std::string name;
    RootCauseKind expected;
    std::vector<DiagnosisEvidence> evidence;
};
```

评估结果保存：案例名、预期根因、实际根因、分数、置信度、明确性和是否通过。

普通故障案例只有同时满足以下条件才算通过：

```text
actual == expected
并且
conclusive == true
```

如果第一候选虽然正确，但 `conclusive=false`，说明当前规则不能可靠地区分该场景，矩阵仍将其标为失败。预期为 `UNKNOWN` 的健康或证据不足案例不要求明确结论。

## 6. 准确率

```text
accuracy = passed cases / all cases
```

准确率的意义不是证明算法永远正确，而是建立一组不会被后续调整破坏的已知场景。真实项目中应分别记录每种根因的案例数量，避免大量简单案例掩盖少数关键场景的失败。

## 7. 示例程序

本课新增：

```text
root_cause_matrix_demo
```

它覆盖四类可判定故障：

1. Master 网线拔除；
2. Slave1 与 Slave2 之间断链；
3. 从站 AL Error；
4. 端口错误持续增长但不掉站。

运行：

```bash
cd course/lesson22
./build/root_cause_matrix_demo
```

预期：

```text
[FAULT_MATRIX] passed=4/4 accuracy=100.0%
[PASS] master cable removed expected=MASTER_LINK_FAILURE ...
[PASS] cable between Slave1 and Slave2 removed expected=BOUNDARY_LINK_FAILURE ...
[PASS] slave AL error expected=SLAVE_INTERNAL_ERROR ...
[PASS] port counters keep increasing expected=LINK_QUALITY_DEGRADATION ...
```

## 8. 如何进行真实标定

不要直接修改默认权重。建议先为每种根因至少采集 5 次重复实验：

| 场景 | 操作 | 预期根因 | 建议次数 |
| --- | --- | --- | ---: |
| M1 | 拔掉 Master 到 Slave0 | MASTER_LINK_FAILURE | 5 |
| B1 | 拔掉 Slave0 到 Slave1 | BOUNDARY_LINK_FAILURE | 5 |
| B2 | 拔掉 Slave1 到 Slave2 | BOUNDARY_LINK_FAILURE | 5 |
| S1 | 制造 SAFEOP + ERROR | SLAVE_INTERNAL_ERROR | 5 |
| Q1 | 制造轻度链路干扰但不掉站 | LINK_QUALITY_DEGRADATION | 5 |
| H1 | 正常运行 | UNKNOWN | 5 |

每次记录：

```text
场景编号
实际物理操作
故障边界
各端口计数增量
AL Status / AL Status Code
第一候选和第二候选分数
confidence / conclusive
是否符合预期
```

只有某类误判能够稳定复现时才调整权重。每次只修改一组相关参数，重新运行故障矩阵和全部 CTest，再比较变化。

## 9. 测试内容

`test_root_cause_calibration` 验证：

- 默认权重保持 Lesson21 的分数和结论；
- 注入权重确实改变分析结果；
- 负权重被拒绝；
- 矩阵同时检查根因和明确性；
- `UNKNOWN` 案例采用正确的验收规则；
- 汇总报告包含预期、实际和准确率。

## 10. 编译与测试

```bash
cd course/lesson22
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build
ctest --output-on-failure
```

只运行本课测试：

```bash
ctest -R '^root_cause_calibration$' --output-on-failure
```

## 11. C++ 知识点

### 默认成员初始化

权重结构为每个字段提供安全默认值，默认构造即可复现 V2.2 基线。

### 构造函数注入

`RootCauseAnalyzer(RootCauseRuleWeights)` 让依赖显式可见，也让测试不依赖全局状态。

### std::move

Analyzer 和 Calibration 接收值参数后移动到成员中，使接口简单，同时避免不必要复制。

### 表驱动测试

将名称、预期值和输入放入 `vector<FaultMatrixCase>`，同一评估逻辑可以处理几十个场景，新增案例时不必复制测试流程。

### 浮点数比较

测试准确率时使用允许误差，而不是直接比较两个计算所得的 `double`。

## 12. 关键文件

```text
include/ethercat_diag/root_cause/root_cause_analyzer.h
include/ethercat_diag/root_cause/root_cause_calibration.h
src/root_cause/root_cause_analyzer.cpp
src/root_cause/root_cause_calibration.cpp
tests/root_cause/test_root_cause_calibration.cpp
apps/root_cause_matrix_demo.cpp
docs/LESSON22_CALIBRATION_DESIGN.md
docs/LESSON22_FAULT_MATRIX.md
```

## 13. 当前进度

```text
V0.1 - V1.2  基础诊断、恢复、部署       完成
V2.0         ioctl 去除生产 shell       完成
V2.1         Port Error                 完成
V2.2         Evidence + Root Cause      完成
V2.2 验收    规则配置化与故障矩阵        Lesson22 完成
V3.0         Web UI                     待开发
```

下一课进入 V3.0 的数据出口：生成原子更新的 `latest_status.json` 和持续追加的 `events.jsonl`，为 HTTP 服务和浏览器页面提供稳定数据源。

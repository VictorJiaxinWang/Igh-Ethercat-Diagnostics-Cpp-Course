# Lesson20 Evidence Layer Implementation Plan

> 本计划按测试驱动顺序执行，每个生产行为必须先由失败测试定义。

**Goal:** 建立 V2.2 标准化诊断证据和 10 秒证据窗口。

**Architecture:** `EvidenceBuilder` 将快照、事件和主动诊断转换为强类型事实；`EvidenceWindow` 只负责短期保存、时间淘汰和故障边界过滤。两者都不访问硬件，也不推断根因。

**Tech Stack:** C++17、STL、CMake、CTest、现有 EtherCAT 诊断数据类型。

**Spec:** `docs/LESSON20_EVIDENCE_DESIGN.md`

## 全局约束

- 保持生产路径无 shell。
- 不增加新的第三方依赖。
- 保持现有 1 Hz Monitor 与每周期一个从站的端口轮询策略。
- 缺失证据与正常证据必须区分。
- Lesson19 的 35 项测试必须全部继续通过。

## 文件结构

- 新建 `include/ethercat_diag/root_cause/diagnosis_evidence.h`：证据类型。
- 新建 `include/ethercat_diag/root_cause/evidence_builder.h`：构建器接口。
- 新建 `src/root_cause/evidence_builder.cpp`：事件、快照和主动诊断映射。
- 新建 `include/ethercat_diag/root_cause/evidence_window.h`：时间窗口接口。
- 新建 `src/root_cause/evidence_window.cpp`：淘汰和边界过滤。
- 新建 `tests/root_cause/test_evidence_builder.cpp`：证据映射测试。
- 新建 `tests/root_cause/test_evidence_window.cpp`：窗口测试。
- 修改 `CMakeLists.txt`：加入生产源和测试。
- 重写 `README.md`：Lesson20 教学内容。

### Task 1: DiagnosisEvidence 与 EvidenceBuilder

- [ ] 编写 `test_evidence_builder.cpp`，用人工字面量验证 Master Link、Slave Lost、四类 Port 事件、Slave error 和 AL 诊断映射。
- [ ] 构建测试目标，确认因证据接口不存在而失败。
- [ ] 添加强类型枚举和结构体；端口 delta 使用 `new_value - old_value`，只接受严格增长事件。
- [ ] 实现 `EvidenceBuilder::build(const NetworkSnapshot&, const std::vector<FaultEvent>&, const std::optional<DiagResult>&)`。
- [ ] 验证历史累计端口数据只保留为原始诊断背景，不进入 `port_errors` 增量集合。
- [ ] 运行 `test_evidence_builder` 并确认通过。

### Task 2: EvidenceWindow

- [ ] 编写 `test_evidence_window.cpp`，覆盖 10 秒下界、过期淘汰、时间倒退和边界过滤。
- [ ] 构建测试目标，确认因窗口接口不存在而失败。
- [ ] 实现构造参数校验、`push()`、`recent()` 和 `relatedToBoundary()`。
- [ ] Master 证据始终保留；Slave/Port 证据只保留边界最后在线从站以及第一个丢失从站和其下游。
- [ ] 运行 `test_evidence_window` 并确认通过。

### Task 3: 文档与整体验证

- [ ] 将项目名更新为 `ethercat_diag_lesson20`，版本保持 V2.2 开发阶段。
- [ ] 重写 README，解释事实、推断、optional、时间窗口和边界隔离。
- [ ] 使用全新 Debug 构建目录编译全部目标。
- [ ] 运行全部 CTest，要求零失败。
- [ ] 运行真实 `esc_diagnostic_probe`，确认 Lesson19 ioctl 能力未回归。

# Lesson 14：用 DiagnosisCoordinator 编排主动诊断

[上一课](../lesson13/README.md) · [课程总目录](../README.md) · [下一课](../lesson15/README.md)

## 本课位置

`ActiveDiagnosis` 已经能读取指定边界，但还没有进入实时事件链。本课新增 `DiagnosisCoordinator` 和统一结果 formatter：只在出现 `SLAVE_LOST` 时定位边界并执行一组 ESC 读取，完成从被动事件到主动证据的闭环。

## 学习目标

- 理解协调器与底层能力对象的职责差异。
- 理解 Burst 主动诊断。
- 使用 `std::optional<DiagResult>` 表达“本帧没有诊断”。
- 理解组装层如何减少 `main()` 中的业务判断。

## 协调器的数据流

```text
previous snapshot + current snapshot + FaultEvent[]
                         |
                         v
               DiagnosisCoordinator
                 |              |
          BoundaryLocator   ActiveDiagnosis
                                  |
                                  v
                    ESC 0x0110/0x0130/0x0134
```

没有 `SLAVE_LOST` 时返回 `std::nullopt`，表示无需输出任何主动诊断。存在丢失事件但没有上一帧时，会形成被拒绝的 `DiagResult`，保留原因，而不是凭空猜边界。

## 什么是 Burst

一次故障触发后，`EscDiagnosticReader` 连续读取三个相关寄存器，这组紧邻的主动操作就是一个诊断 Burst。它比把三个地址分散到三个 1 Hz 周期更接近同一故障时刻，也便于把一组结果作为一个 `DiagResult` 输出。

Burst 不代表无限重试。单个地址失败时仍读取后续地址，结果标记为 partial，从而尽量保留可获得的证据。

本课的 `DiagnosisCoordinator` 尚未加入显式 Cooldown；Cooldown 在 Lesson15 与恢复 episode 一起加入。因此阅读代码时要区分“本课的单次事件触发”与后续版本的“时间窗口抑制重复触发”。

## 结果格式化

`formatDiagnosisResult()` 将结果分为：

- `rejected`：输入无效，没有发起读取。
- `partial`：已尝试，但至少一个寄存器失败。
- `success`：三个寄存器全部成功。

formatter 同时输出边界、原始十六进制值和解码文本。它不读取设备，也不改变诊断状态，所以可以用纯数据测试。

## 构建和真实验证

```bash
cd course/lesson14
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build && ctest -R '^(active_diagnosis|diagnosis_coordinator|diagnosis_result_formatter)$' --output-on-failure
cd ..
./build/ethercat_diag_demo
```

拔掉下游链路后，预期依次看到 fault event 和 `[ACTIVE_DIAG]` 块。若 `reg_read` 权限不足，会得到 partial/error；先检查用户组，不要把权限问题误判成 EtherCAT 故障。

## 测试重点

- 非 SLAVE_LOST 事件不触发诊断。
- 有上一帧时定位真实边界。
- 没有上一帧时返回 rejected，而不是访问负位置。
- 多事件数组中按设计处理第一个丢站触发。
- success/partial/rejected 的格式和寄存器错误保留完整。

## 完成标准

能够解释“事件检测、边界定位、主动读取、结果格式化”为什么是四个独立职责，并观察一次真实 Burst。下一课将把一连串故障帧归为同一个 episode，加入 Cooldown 并自动识别恢复。

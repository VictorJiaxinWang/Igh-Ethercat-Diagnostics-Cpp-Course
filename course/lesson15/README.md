# Lesson 15：故障 Episode、Cooldown 与自动恢复识别

[上一课](../lesson14/README.md) · [课程总目录](../README.md) · [下一课](../lesson16/README.md)

## 本课位置

一次物理断线可能产生多种事件和多帧抖动。若每个事件都执行 Burst，会重复访问设备并刷屏；只识别故障又无法知道网络何时恢复。本课完成 V1.1：加入 `RecoveryTracker`、诊断 Cooldown 和恢复后的重新武装。

## 学习目标

- 理解跨多帧的故障 episode 状态。
- 理解 Burst 与 Cooldown 的关系。
- 学会用 `std::any_of/all_of/find_if` 表达集合条件。
- 理解恢复必须验证拓扑身份，而不只是数量。

## 什么是自动识别恢复

故障开始时，`RecoveryTracker` 从上一份健康快照记录：预期从站数量和所有 position；同时记录开始时间。故障持续期间更新最小从站数和曾缺失位置。只有满足以下条件才宣布恢复：

1. Master link 已 UP。
2. 当前从站数至少恢复到 episode 开始前数量。
3. 原来期望的每一个 position 都重新出现。

仅从 2 台回到 4 台不够。如果恢复的是不同 position，拓扑身份仍不一致。

产生的 `RecoveryEvent` 包含故障开始/恢复时间、持续毫秒数、故障最低从站数、恢复后数量和恢复位置。事件产生后 episode 被清空，连续健康帧不会重复报恢复。

## Burst、Cooldown 与恢复

- Burst：一次故障触发时连续读取 `0x0110/0x0130/0x0134`。
- Cooldown：记录上次真正尝试诊断的时间，默认 10 秒；窗口内新的丢站事件不再触发 Burst。
- Recovery：独立判断整个拓扑已经恢复；恢复后调用 `resetCooldown()`，使下一次新故障无需等待旧窗口结束。

三者协作但不是同一个概念：Burst 负责采证，Cooldown 负责节流，Recovery 负责划分故障 episode。

代码还防止时间戳倒退时发生无符号下溢：只有 `event.timestamp_ms >= last_diagnosis_ms` 才做差值比较。板卡无 RTC 时这个细节尤其重要。

## 代码地图

- `recovery_tracker.h/.cpp`：episode 数据和恢复判定。
- `diagnosis_coordinator.h/.cpp`：新增 cooldown 时间与 reset。
- `diag_types.h`：新增 `RecoveryEvent`。
- `apps/ethercat_diag_demo.cpp`：按顺序处理事件、诊断、恢复和黑匣子。
- `test_recovery_tracker.cpp`：用快照序列验证状态机。

## 构建和插拔测试

```bash
cd course/lesson15
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build && ctest -R '^(recovery_tracker|diagnosis_coordinator)$' --output-on-failure
cd ..
./build/ethercat_diag_demo
```

保持运行，拔线后等待事件和主动诊断，再插回。应只产生一次恢复记录，内容类似：

```text
[RECOVERY] ... slaves=2->4 duration=...s recovered_positions=2,3
```

## 建议状态序列测试

- 第一帧健康不产生恢复。
- 4 → 2 启动 episode，但同一帧不能立即恢复。
- 故障继续变为 1 台，minimum 更新为 1。
- 数量恢复但缺少原 position，不恢复。
- link 仍 DOWN，不恢复。
- 全部原位置返回且 link UP，只产生一次恢复。
- 新的第二次故障可以建立新的 episode。
- Cooldown 内重复丢失不诊断；超时后允许；恢复 reset 后立即允许。

## 完成标准

能够画出一次 episode 的起止条件，并解释为什么从站数量相等不等于拓扑恢复。下一课把程序交给 systemd 管理，使它具备开机启动、自动重启和统一日志。

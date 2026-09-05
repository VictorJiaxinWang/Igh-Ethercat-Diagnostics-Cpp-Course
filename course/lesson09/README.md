# Lesson 09：从快照变化中检测故障事件

[上一课](../lesson08/README.md) · [课程总目录](../README.md) · [下一课](../lesson10/README.md)

## 本课位置

监控循环已经连续产生快照，但屏幕上的变化仍要靠人观察。本课引入有状态的 `EventDetector`，自动比较当前帧和上一帧，形成结构化 `FaultEvent`，覆盖 V0.5 Slave Count Event 和 V0.6 Lost Slave Detection。

## 学习目标

- 理解 `std::optional` 如何表达“第一帧没有上一帧”。
- 理解有状态对象与连续输入序列测试。
- 区分总数变化、具体位置丢失和 AL 状态变化。
- 进一步理解 `[&detector]` 引用捕获。

## 事件模型

`FaultEvent` 保存时间、事件类型、相关从站位置、旧值、新值和可读描述。本课定义：

- `MASTER_LINK_DOWN/UP`
- `SLAVE_COUNT_CHANGED`
- `SLAVE_LOST`
- `SLAVE_STATE_CHANGED`

第一帧只建立基线，不产生事件。此后每次 `process(current)` 都与内部 `previous_` 比较，完成后把 current 保存为下一轮基线。

## 为什么不能只比较从站数量

从 4 变成 3 能说明少了一个，却不能说明哪个位置消失。`EventDetector` 遍历上一帧的每个位置，在当前帧查找；找不到才产生 `SLAVE_LOST`。数量相同也不一定网络相同，例如一个设备消失、另一个新设备出现。因此“总数变化”和“身份/位置变化”是不同证据。

对仍存在的相同 position，再比较 `AlState`，从而识别 PREOP → OP 等状态切换。

## 对象连接

```cpp
[&detector](const NetworkSnapshot& snapshot) {
    const std::vector<FaultEvent> events =
        detector.process(snapshot);
}
```

必须让每轮调用都落在同一个 detector 上，因为 `previous_` 是它的记忆。若每次临时创建 detector，它永远只看到“第一帧”；若错误地捕获了不符合预期的副本，外部对象和回调内部对象的状态会分叉。

## 构建与验证

```bash
cd course/lesson09
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build && ctest -R '^event_detector$' --output-on-failure
cd ..
./build/ethercat_diag_demo
```

真实拔线时通常会同时看到 count changed 和一个或多个 lost 事件；从站 AL 状态切换时会看到 state changed。

## 测试时间线

不要只测单帧，应构造：

```text
frame0: link up, positions 0 1 2 3
frame1: link up, positions 0 1
frame2: link up, positions 0 1, Slave1 状态变化
frame3: link down
frame4: link up
```

分别断言事件的数量、顺序、位置、旧新值，并确认完全相同的连续快照不产生事件。

## 完成标准

能够解释为什么 `EventDetector` 不是纯函数，以及如何避免第一帧误报。下一课会把事件发生前后的快照保存成可离线分析的黑匣子文件。

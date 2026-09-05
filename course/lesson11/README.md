# Lesson 11：定位 EtherCAT 故障边界

[上一课](../lesson10/README.md) · [课程总目录](../README.md) · [下一课](../lesson12/README.md)

## 本课位置

知道 Slave2、3 消失仍不足以指导现场排查。线型 EtherCAT 拓扑中，下游多个设备同时消失往往意味着断点位于“最后在线设备”和“第一个丢失设备”之间。本课用 `BoundaryLocator` 完成 V0.7。

## 学习目标

- 理解拓扑前缀和故障边界的工程含义。
- 使用 `std::set` 和 `std::optional` 表达查找结果。
- 区分“找不到故障”与“边界在 Master 后”。
- 理解算法假设和不可判定情况。

## 边界模型

```cpp
struct FaultBoundary
{
    int last_alive_slave{-1};
    int first_lost_slave{-1};
    bool valid{false};
};
```

`last_alive_slave == -1` 且 `valid == true` 表示第一个从站已经丢失，疑似边界是 Master 与 Slave0 之间；`valid == false` 则表示没有从两帧中找到丢失位置。这两个状态不能混为一谈。

## 算法

1. 将当前快照的所有 position 放入 `std::set<int>`。
2. 遍历上一帧，找到当前不存在的最小 position，即 `first_lost`。
3. 在当前仍存在且 position 小于 `first_lost` 的设备中找最大值，即 `last_alive`。
4. 返回有效边界。

示例：上一帧 `[0,1,2,3]`，当前 `[0,1]`，结果为 `1 <-> 2`。上一帧 `[0,1]`，当前为空，结果为 `Master <-> 0`。

## 为什么读取最后在线从站

第一个丢失从站通常已经无法通信，主动读取它大概率只得到超时。故障边界上游的最后在线从站仍可访问，其 ESC DL Status 能提供端口链路等证据。因此后续 `ActiveDiagnosis` 选择 `last_alive_slave`。

## 构建与验证

```bash
cd course/lesson11
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build && ctest -R '^boundary_locator$' --output-on-failure
cd ..
./build/ethercat_diag_demo
```

真实拔掉 Slave1 与 Slave2 之间的链路，预期输出类似：

```text
[BOUNDARY] Suspected location: Slave1 <-> Slave2
```

## 测试与算法边界

覆盖末尾丢失、中间以后全部丢失、Slave0 开始丢失、没有丢失、当前顺序变化和非连续 position。算法基于 position 身份，不应仅比较 vector 下标。

当前算法给出“疑似”边界，假设掉线形成从某点开始的下游缺失。多个独立断点、设备被替换或环网冗余需要更多端口和计数器证据，留给后续版本。

## 完成标准

能够手算三组前后拓扑的 `FaultBoundary`，并解释 `-1` 在有效与无效结果中的不同含义。下一课开始读取 ESC 寄存器，为边界提供硬件状态证据。

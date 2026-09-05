# Lesson 02：用 C++ 数据结构表达 EtherCAT 网络

[上一课](../lesson01/README.md) · [课程总目录](../README.md) · [下一课](../lesson03/README.md)

## 本课位置

上一课只输出文本。本课先不连接真实主站，而是在内存中建立后续所有模块共同使用的数据模型：`MasterSnapshot`、`SlaveSnapshot` 和 `NetworkSnapshot`。

## 学习目标

- 掌握 `struct`、`enum class`、`std::string` 和 `std::vector`。
- 理解聚合初始化、范围 `for`、引用和 `const`。
- 理解“先定义领域模型，再实现采集方式”的设计价值。

## EtherCAT 背景

一次诊断采样至少要记录主站状态和有序从站列表。EtherCAT 从站在总线中具有物理位置，AL 状态通常包括 INIT、PREOP、SAFEOP 和 OP。诊断算法以后比较的是两次结构化快照，而不是直接比较终端文本。

`NetworkSnapshot` 是一个组合对象：它拥有一个 `MasterSnapshot` 和一个动态数组 `std::vector<SlaveSnapshot>`。从站数量在运行时才知道，`vector` 比固定长度 C 数组更合适，并自动管理内存。

## 代码地图

本课只有 `snapshot.cpp`：

- `enum class AlState`：强类型 AL 状态。
- `MasterSnapshot`：时间、主站编号、链路、从站数和阶段。
- `SlaveSnapshot`：位置、alias、在线状态、AL 状态和名称。
- `NetworkSnapshot`：一次一致的全网观察结果。
- `alStateToString()`：枚举到显示文本的映射。
- `printSnapshot()`：只读遍历快照。

## 关键 C++ 思想

`enum class` 不会把 `INIT` 等名称泄漏到外层作用域，也不会随意隐式转换成整数。它比 C 风格枚举更适合表达有限状态。

```cpp
for (const SlaveSnapshot& slave : snapshot.slaves)
```

这里的 `&` 表示引用，避免复制包含 `std::string` 的整个从站对象；`const` 保证打印函数不能修改原数据。`push_back({ ... })` 使用聚合初始化构造从站并追加到 vector。

## 编译与运行

```bash
cd course/lesson02
g++ -std=c++17 -Wall -Wextra -Wpedantic -O0 -g snapshot.cpp -o snapshot
./snapshot
```

程序使用手工数据，其中 Slave3 被设置为离线。重点不是数值本身，而是确认一个统一对象可以完整表达网络状态。

## 设计讨论

快照是某一时刻的整体。如果 Master 信息来自时刻 A、Slave 列表来自时刻 B，故障判断可能产生矛盾。因此后续 reader 应先构造完整候选对象，全部成功后再交给上层。这一“原子快照”思想会在 Lesson07 和 Lesson17 中真正实现。

## 测试思考

本课数据由 `main()` 手工构造，先做观察性测试：确认在线从站显示状态，离线从站进入 OFFLINE 分支，vector 的输出顺序与插入顺序一致。然后分别加入空 vector、UNKNOWN 状态和名称含空格的从站。这里先学习从需求列出输入类别，Lesson04 起会把这些类别写成独立自动测试。

## 练习与完成标准

- 增加 `bool active` 和 `bool has_error` 字段并打印。
- 新增 `UNKNOWN` 状态的从站，确认 `switch` 有安全回退。
- 尝试去掉 `const` 和引用，思考语义和复制成本的变化。

能够画出三个结构的包含关系，并解释为什么从站集合使用 `vector`，即可进入 Lesson03。

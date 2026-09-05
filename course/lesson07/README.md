# Lesson 07：统一读取 `NetworkSnapshot`

[上一课](../lesson06/README.md) · [课程总目录](../README.md) · [下一课](../lesson08/README.md)

## 本课位置

Lesson04 和 Lesson05 分别取得 Master 与 Slave 数据，但上层仍要自己协调两条命令。本课引入 `EthercatReader`，把采集、解析、时间戳和主站编号组合成一次完整读取，完成 V0.3。

## 学习目标

- 理解类、构造函数、成员变量和对象职责。
- 理解 `std::function` 与依赖注入。
- 理解局部 candidate、移动赋值和原子提交。
- 理解 `system_clock` 时间戳与输入校验。

## 设计思想

`EthercatReader` 对调用者提供一个稳定接口：

```cpp
bool readSnapshot(int master_index, NetworkSnapshot& snapshot);
```

调用者不需要知道内部执行两条命令，也不需要自己组合解析器。默认构造函数使用真实 `execCommand`；另一个构造函数接受 `CommandExecutor`，测试可传入 Lambda 返回预设结果。

这是一种轻量依赖注入：不是在类中写死所有外部行为，而是把变化的边界作为依赖传入。以后从 shell 迁移到 ioctl 时，上层仍围绕 `NetworkSnapshot` 工作。

## 数据流与代码地图

```text
EthercatReader::readSnapshot(0)
  -> ethercat master -m 0 -> parseMasterOutput
  -> ethercat slaves -m 0 -> parseSlavesOutput
  -> timestamp_ms + master_index
  -> 一次性提交 NetworkSnapshot
```

- `include/diag_types.h`：统一领域类型，消除 Master/Slave 头文件里的重复定义。
- `include/ethercat_reader.h`：reader 接口与可注入执行器类型。
- `src/ethercat_reader.cpp`：输入检查、两阶段读取和原子提交。
- `tests/test_ethercat_reader.cpp`：模拟命令返回，不需要真实总线。

## 原子提交为什么重要

实现首先创建 `NetworkSnapshot candidate`。只有 Master 命令、Master 解析、Slave 命令和 Slave 解析全部成功，才执行：

```cpp
snapshot = std::move(candidate);
```

如果 Slave 命令失败，调用者原有的 `snapshot` 保持不变。否则一个“Master 显示 4 个从站但列表为空”的半成品可能制造假故障。

## 时间戳

本课用 `std::chrono::system_clock` 生成自 epoch 起的毫秒数，适合写入日志并与外部时间对照。它会受手动校时影响；控制 1 Hz 周期时不能使用它，Lesson08 将使用单调的 `steady_clock`。

## 构建与测试

```bash
cd course/lesson07
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
./build/ethercat_diag_demo
cd build && ctest --output-on-failure
```

重点测试负 master index、空 executor、Master 失败、Slave 失败、解析失败、命令参数正确和失败时旧快照不变。

## 完成标准

能够解释两个构造函数的不同用途，并能写一个 Lambda 假执行器记录收到的命令。下一课将把单次读取放入稳定的 1 Hz 循环。

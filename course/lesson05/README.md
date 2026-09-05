# Lesson 05：解析 `ethercat slaves`

[上一课](../lesson04/README.md) · [课程总目录](../README.md) · [下一课](../lesson06/README.md)

## 本课位置

本课完成 V0.2：把每行 Slave 输出解析为有序的 `std::vector<SlaveSnapshot>`。相较 Master，难点是多行、alias/相对位置、AL 状态、错误标志和包含空格的名称。

## 学习目标

- 综合使用 vector、循环、字符串流和枚举映射。
- 理解绝对位置、alias 和相对位置。
- 学会处理变长尾部字段和未知状态。
- 掌握“结果原子提交”和表驱动测试思想。

## EtherCAT 地址背景

Slave 的 `position` 是沿总线的绝对顺序。配置 alias 可把设备分组；同一 alias 下的 `relative_position` 用于区分成员。名称可能包含多个空格，不能简单地把整行按空格切成固定数量字段后丢弃尾部。

AL 状态包括 INIT、PREOP、SAFEOP、OP。命令输出中可能带错误标记，解析时要把状态和错误分开表达；未知字符串映射为 `UNKNOWN`，而不是崩溃或假装成 OP。

## 代码地图

- `slave_parser.h`：`AlState`、`SlaveSnapshot` 和解析接口。
- `slave_parser.cpp`：非负整数解析、裁剪、状态映射和逐行构造。
- `main.cpp`：运行 `ethercat sl -m 0` 并展示所有从站。
- `test_slave_parser.cpp`：覆盖真实格式和异常输入。
- `test_string.cpp`：学习阶段用于观察字符串处理的小实验，不是正式模块。

## 关键实现原则

解析到局部 vector：

```text
输出文本 -> local parsed_slaves -> 全部行合法 -> move/assign 到输出
```

如果第 4 行失败，原输出 vector 应保持原样，不能留下前三个从站。这一点对后续诊断很重要：部分拓扑可能被误判为掉站。

整数必须拒绝负值、空字符串、溢出和尾随非空白字符。名称则应保留字段内部空格，只裁掉两端空白。

## 编译与运行

```bash
cd course/lesson05
g++ -std=c++17 -Wall -Wextra -Wpedantic -O0 -g \
    main.cpp command_runner.cpp slave_parser.cpp -o main
./main
```

测试：

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -O0 -g \
    test_slave_parser.cpp slave_parser.cpp -o test_slave_parser
./test_slave_parser
```

## 建议测试矩阵

- 0、1、多个从站。
- alias 为 0 和非零，同一 alias 的相对位置递增。
- 四种 AL 状态、未知状态、带错误标记状态。
- 名称为空、包含空格、包含制表符。
- 中间一行损坏，确认整个解析失败且旧结果不变。
- position/alias 负数、溢出或尾随字符。

## 完成标准

能独立解释某个真实输出行如何落到结构体每个字段，并能用 GDB 在解析循环中观察当前行和候选对象。下一课将结束手写长编译命令，引入 CMake 和 CTest。

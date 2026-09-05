# Lesson 04：解析 `ethercat master`

[上一课](../lesson03/README.md) · [课程总目录](../README.md) · [下一课](../lesson05/README.md)

## 本课位置

Lesson03 已经取得原始文本，但字符串还不能直接参与故障判断。本课把 Master 输出转换为结构化字段，完成项目 V0.1。

## 学习目标

- 学会使用 `std::istringstream`、逐行解析和字符串裁剪。
- 理解 parser 与 command runner 分离的原因。
- 学会设计正常、缺字段、非法数字和格式扰动测试。
- 理解输出参数以及失败时不提交半成品。

## 设计思想

采集和解析是两种变化原因：命令执行可能换成 ioctl，文本格式也可能单独变化。`parseMasterOutput(output, snapshot)` 因而是纯文本边界，不负责运行命令。

解析器确认必需字段都出现且数值合法后，才赋给调用者的 `snapshot`，所以普通失败路径不会把半解析结果直接交出去。

需要特别留意：本课当前代码把 `MasterSnapshot parsed` 放在了文件作用域。它虽然能完成当前单线程练习，但这是不必要的共享可变状态，使函数不可重入，也不适合未来多线程使用。更成熟的写法应把 `parsed` 移入 `parseMasterOutput()`，每次调用都从新的局部候选对象开始。阅读课程代码时应把这一点当作可识别、可改进的阶段性实现，而不是推荐模式。

## 代码地图

- `master_parser.h`：`MasterSnapshot` 和 `parseMasterOutput()` 接口。
- `master_parser.cpp`：`trim()`、逐行匹配和安全数字转换。
- `main.cpp`：执行 `ethercat master -m 0`，检查退出码，再解析和输出。
- `test_master_parser.cpp`：不依赖真实 EtherCAT 的解析测试。

主程序的数据流：

```text
ethercat master -> CommandResult -> parseMasterOutput -> MasterSnapshot
```

任何一步失败都返回非零退出码，并通过 `std::cerr` 输出原因。

## 编译与运行

```bash
cd course/lesson04
g++ -std=c++17 -Wall -Wextra -Wpedantic -O0 -g \
    main.cpp command_runner.cpp master_parser.cpp -o master_demo
./master_demo
```

测试：

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -O0 -g \
    test_master_parser.cpp master_parser.cpp -o test_master_parser
./test_master_parser
```

## 如何系统设计解析测试

至少覆盖：完整正常输出、字段顺序变化、前后空格、Link DOWN、Active yes/no、Slave 数为 0、必需字段缺失、数字后带垃圾字符、负数和超出 `int` 范围。还应连续调用解析器并考虑可重入性，用测试推动文件作用域 `parsed` 改为局部对象。测试不是猜特殊字符串，而是在覆盖“合法类别、边界类别、非法类别”。

## 常见问题

- 直接用 `std::stoi` 但不检查消费字符数，可能把 `12abc` 当作 12。
- 先修改输出对象再发现错误，会留下部分字段。
- 把终端当前输出复制成唯一测试，只覆盖了一个状态。

## 完成标准

能够解释 parser 为什么不调用 `ethercat`，并能让一个缺失字段的用例先失败、修正后通过。下一课使用类似方法解析更复杂的多行 Slave 列表。

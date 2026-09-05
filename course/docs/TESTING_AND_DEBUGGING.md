# 测试设计与 GDB 调试

## 1. 为什么诊断软件尤其需要测试

诊断程序平时长期安静运行，真正有价值的路径只在断线、输出损坏、权限变化或 ABI 不匹配时出现。只测试“4 个从站都正常”会留下大量盲区。测试的目标不是凑数量，而是覆盖输入空间的不同类别、状态转换和系统边界。

## 2. 从需求推导用例

对一个函数依次问：

1. 正常输入是什么？
2. 最小值、最大值和边界外是什么？
3. 空输入、缺字段、多余空格、未知枚举会怎样？
4. 外部依赖在哪一步可能失败？
5. 失败后输出对象是否保持有效？
6. 连续调用时，内部状态如何变化？

例如 `readSnapshot(master_index)` 至少形成这些等价类：正常 Master/Slave、负 master、open 失败、ABI 不匹配、Master ioctl 失败、第 N 个 Slave ioctl 失败、数量溢出和未知状态。无需测试每个整数，但要测试每类行为及关键边界。

## 3. 三个测试层次

### 纯函数测试

解析器、位域 decoder、formatter 输入固定字符串或整数，输出完全确定。这类测试最快、最容易做到表驱动。

### 状态对象测试

`EventDetector`、`Blackbox`、`RecoveryTracker` 要输入一串快照，而不是只调用一次。测试应写成时间序列：正常 → 掉线 → 继续故障 → 恢复，并检查每个阶段不该发生和应该发生的输出。

### 系统边界测试

命令和 ioctl 不应在每个单元测试里访问真实机器。通过 `std::function` 注入假执行器或 `LinuxCalls`，测试可以记录参数、模拟 `errno`、控制第几次调用失败，并检查资源释放。最后再用少量板级测试验证真实驱动。

## 4. 原子更新

常见错误是边解析边写入调用者对象：前三行成功、第四行失败后，调用者得到一个看似可用的半成品。正确方法是写入局部 candidate：

```cpp
NetworkSnapshot candidate;
// 完整读取并校验 candidate
snapshot = std::move(candidate); // 只在全部成功后提交
```

相应测试要预置一个有辨识度的旧对象，制造中途失败，再断言旧对象未改变。

## 5. CTest

Lesson06 起使用：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build && ctest --output-on-failure
```

只运行一项：

```bash
ctest -R '^event_detector$' --output-on-failure
```

如果出现 `No tests were found`，先确认当前位置是包含 `CTestTestfile.cmake` 的构建目录；旧版 CMake 环境下最稳妥的写法是先 `cd build` 再运行 `ctest`。还要确认顶层 `CMakeLists.txt` 调用了 `enable_testing()` 和 `add_test()`。

## 6. assert 与 Release

标准 `assert()` 在定义 `NDEBUG` 后会被编译掉。若测试把所有检查都写成 assert，Release 下不仅失去检查，还可能出现“变量未使用”警告。Lesson17 对测试目标增加 `-UNDEBUG`，保证 Release 测试仍执行断言。生产代码不能依赖 assert 处理可恢复输入错误。

## 7. GDB 基础流程

Debug 构建：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
gdb ./build/test_al_status_code_decoder
```

常用命令：

```text
break main                 在函数入口断点
break file.cpp:61          在源码行断点
run                        启动
next                       单步但不进入函数
step                       单步并进入函数
finish                     跑到当前函数返回
print variable             查看变量
display variable           每次停止自动显示
backtrace                  查看调用栈
frame 1                    切换栈帧
continue                   继续到下一断点
quit                       退出
```

看到 `has no line number information`，通常说明目标或相关对象没有用 `-g` 编译、正在调试 Release 构建，或者断点已经进入 libc。`assert.c: No such file or directory` 并不表示项目丢了文件，而是断言失败后进入系统 libc 的 `__assert_fail`；真正原因仍是提示中的项目断言，例如：

```text
info.description == test_case.expected_description
```

应使用 `backtrace` 回到项目栈帧，打印实际值和期望值，再检查表驱动数据或 decoder 映射。

## 8. 板级验收

自动测试不能证明网线真的能被识别。版本完成前还应验证：

- 稳定运行若干分钟，周期无漂移或异常进程增长。
- 拔掉不同拓扑位置，丢失位置和边界符合预期。
- 恢复后只产生一次恢复事件。
- JSONL 可逐行解析，包含故障前后帧。
- systemd 重启和整机重启后服务恢复。
- shell/ioctl 迁移时使用稳定性保护做多次数据对比。

每次测试记录“环境、操作、期望、实际”，比只写“测试通过”更利于以后回归。

# Lesson 08：实现可测试的 1 Hz Monitor

[上一课](../lesson07/README.md) · [课程总目录](../README.md) · [下一课](../lesson09/README.md)

## 本课位置

V0.3 只能手动读取一次。本课实现 V0.4：守护进程的核心监控循环，每秒读取一次快照，成功时交给 handler，并能响应 Ctrl+C 或 systemd 的停止信号。

## 学习目标

- 理解 `std::chrono::steady_clock` 与 `sleep_until()`。
- 理解回调、Lambda、`std::function` 和按引用捕获。
- 理解信号处理的最小安全模式。
- 学会测试时间循环而不让测试真的等待。

## 为什么使用绝对 deadline

如果每轮工作结束后简单 `sleep_for(1s)`，实际周期等于“读取耗时 + 处理耗时 + 1s”，误差会持续累积。`Monitor` 保存 `next_deadline`，每轮执行：

```cpp
next_deadline += interval;
sleep_until(next_deadline);
```

这样一次处理稍慢不会永久推迟所有后续周期。`steady_clock` 只保证单调前进，不受 NTP 或手动设置日期影响，正适合调度间隔。

## Monitor 的四个可替换角色

- `SnapshotReader`：给定 master index，尝试填充快照。
- `SnapshotHandler`：只在读取成功时处理快照。
- `WaitUntil`：生产环境睡眠到 deadline，测试环境记录 deadline 后立即返回。
- `ContinuePredicate`：决定是否继续，生产环境读取停止标志，测试可控制迭代次数。

`Monitor` 因而只负责周期编排，不负责 EtherCAT 命令、打印或信号安装。

## Lambda 捕获

```cpp
[&reader](int master_index, NetworkSnapshot& snapshot) {
    return reader.readSnapshot(master_index, snapshot);
}
```

`[&reader]` 表示 Lambda 保存对外部 `reader` 的引用。它不会创建新的 reader；调用发生在原对象上。必须保证 `reader` 比保存该 Lambda 的 `Monitor` 活得更久。本课两者都位于 `main()` 同一作用域，且 reader 先创建，所以成立。

## 信号与优雅退出

SIGINT 来自 Ctrl+C，SIGTERM 通常来自 `systemctl stop`。信号处理函数只把 `volatile std::sig_atomic_t` 标志设为 1，不在信号上下文中使用 iostream、分配内存或做复杂工作。正常循环看到标志后退出，由普通代码清理对象。

## 构建、运行和测试

```bash
cd course/lesson08
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
./build/ethercat_diag_demo
# Ctrl+C 停止
cd build && ctest --output-on-failure
```

`test_monitor.cpp` 应重点验证：非法 master/interval/空回调被拒绝；读取成功才调用 handler；失败后循环仍可继续；WaitUntil 收到等间隔 deadline；停止谓词终止循环。

## 常见问题

- 捕获局部对象引用后让 Lambda 活得更久，会产生悬空引用。
- 用 `system_clock` 调度，人工改时间可能导致长睡眠或连续唤醒。
- 在信号处理器里直接打印，存在异步信号安全问题。

## 完成标准

能够用假的 `WaitUntil` 在毫秒内测试多轮“1 秒周期”，并说明 `sleep_until` 相比 `sleep_for` 的好处。下一课将比较相邻快照，把状态变化变成事件。

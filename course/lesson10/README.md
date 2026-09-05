# Lesson 10：环形缓冲区与 JSONL 故障黑匣子

[上一课](../lesson09/README.md) · [课程总目录](../README.md) · [下一课](../lesson11/README.md)

## 本课位置

事件发生后才开始记录已经太晚，因为故障前状态往往最有价值。本课实现 V0.8 Ring Buffer 和 V0.9 Fault JSONL：平时只保留最近窗口，首次故障触发后继续记录固定帧数，再整体落盘。

## 学习目标

- 理解 `std::deque`、固定容量环形历史和状态机。
- 理解 `std::filesystem`、文件流与错误检查。
- 理解 JSONL 相比单个巨大 JSON 的特点。
- 学会测试容量边界、状态转换和字符串转义。

## Blackbox 状态机

```text
RECORDING
  保存最近 capacity 帧，超出时 pop_front
       |
       | trigger(首次故障)
       v
POST_FAULT_RECORDING
  不再丢弃故障前历史，继续收集 post_fault_capacity 帧
       |
       v
SAVING
  停止接收新帧，允许 saveToFile
```

后续事件不会覆盖第一次 trigger，因为第一次故障定义了本次证据窗口。构造函数拒绝 0 容量，这类编程配置错误使用 `std::invalid_argument`，与运行时一次采样失败不同。

## 为什么选择 deque

`std::deque` 能在头尾高效插入和删除。平时每来一帧 `push_back`，超过容量就 `pop_front`，内存占用受控。1 Hz 下 `Blackbox(30, 10)` 大致表示故障前 30 秒和故障后 10 秒；实际时间仍取决于有效快照频率。

## JSONL 设计

每行是一个完整 JSON 对象：多行 snapshot，最后一行 trigger event。JSONL 可以流式读取；某一行损坏时其他行仍可能使用，也便于 `grep`、日志采集器和后续脚本处理。

字符串必须转义引号、反斜线、换行、制表符和控制字符。直接拼接未经转义的从站名称会生成非法 JSON。

`makeUniqueBlackboxPath()` 使用时间戳并在冲突时产生不同路径，避免覆盖已有证据。

## 构建与运行

```bash
cd course/lesson10
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build && ctest -R '^(blackbox|blackbox_filename)$' --output-on-failure
cd ..
./build/ethercat_diag_demo
```

触发故障并等待后窗口完成后，检查 `logs/fault_*.jsonl`：

```bash
wc -l logs/fault_*.jsonl
tail -n 3 logs/fault_*.jsonl
```

## 测试重点

- 推入 `capacity + 1` 帧后最老帧被丢弃。
- trigger 前后状态正确，重复 trigger 不替换事件。
- 故障后刚好 N 帧进入 SAVING，边界不能多一或少一。
- SAVING 后 push 不改变缓冲区。
- 未到 SAVING 时拒绝保存；无法打开文件返回失败。
- 名称和描述含特殊字符时仍生成合法 JSON。

## 当前局限

本课的 blackbox 完成一次保存后不自动重新武装，这是阶段性实现。生产系统需要明确一次故障文件的生命周期、磁盘容量、轮转和断电写入策略。

## 完成标准

能够画出三态转换，并根据 1 Hz、前 30 帧、后 10 帧解释文件包含的时间窗口。下一课使用前后快照进一步定位故障发生在哪个拓扑边界。

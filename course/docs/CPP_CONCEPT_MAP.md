# C++17 知识地图

本文把课程中出现的 C++ 概念串联起来。它不是语法大全，而是说明每个概念为什么会在诊断程序中出现。

## 1. 从 C 迁移到 C++

| 概念 | 首次重点课程 | 在项目中的作用 |
| --- | --- | --- |
| `std::cout/std::cerr` | Lesson01 | 类型安全的标准输出与错误输出 |
| `std::string` | Lesson02 | 保存状态、名称和错误消息，自动管理内存 |
| `struct` | Lesson02 | 表达 Master、Slave、Snapshot 等领域数据 |
| `enum class` | Lesson02 | 避免状态枚举污染命名空间和隐式整数转换 |
| `std::vector` | Lesson02 | 保存数量动态变化的从站和事件 |
| 引用与 `const` | Lesson02 | 避免复制，并表达“只读”意图 |
| 头文件/源文件分离 | Lesson03 | 暴露接口、隐藏实现、支持多翻译单元 |
| 类和构造函数 | Lesson07 | 把依赖与状态绑定成职责明确的对象 |
| `std::function` | Lesson07/08 | 接收真实实现或测试替身 |
| Lambda | Lesson08/09 | 在组装层连接 reader、handler 和状态对象 |
| `std::chrono` | Lesson07/08 | 时间戳、稳定周期和故障持续时间 |
| `std::optional` | Lesson09/11 | 明确表达“可能没有前一帧/事件/结果” |
| `std::deque` | Lesson10 | 高效维护固定容量的前后历史窗口 |
| `std::filesystem` | Lesson10 | 创建日志目录并组合安全路径 |
| RAII | Lesson17 | `IghMasterDevice` 析构时自动关闭文件描述符 |
| 删除拷贝 | Lesson17 | 防止同一 fd 被多个对象重复关闭 |
| 移动语义 | Lesson07～17 | 转移快照、回调或 reader 所有权 |

## 2. 值、引用和生命周期

`const NetworkSnapshot& snapshot` 表示函数借用现有对象且不修改它。相比按值传递，它不会复制整个从站数组。成员变量保存对象时通常按值持有，例如 `ActiveDiagnosis` 持有 `EscDiagnosticReader`，生命周期随外层对象自动结束。

Lambda 捕获决定函数体能访问哪些外部对象：

```cpp
[&detector](const NetworkSnapshot& snapshot) {
    const auto events = detector.process(snapshot);
}
```

`&detector` 表示按引用捕获，不复制 `detector`。这很重要，因为 `EventDetector` 内部保存上一帧快照；若误捕获了另一个副本，状态变化可能发生在错误对象上。引用捕获要求被捕获对象比 Lambda 活得更久。本项目中这些对象都在 `main()` 中先创建，再传给生命周期更短的 `Monitor`，因此安全。

## 3. 依赖注入

课程没有为了“使用设计模式”而引入复杂框架，而是使用构造函数和 `std::function` 注入边界：

```cpp
using SnapshotReader =
    std::function<bool(int, NetworkSnapshot&)>;
```

生产环境注入真实 EtherCAT reader；测试注入一个可控 Lambda。这样 `Monitor` 只关心“能否获得快照”，不关心数据来自 shell、ioctl 还是测试数组。Lesson17 正是利用这个边界替换底层技术，而上层检测逻辑基本不变。

## 4. 状态机与不变量

`Blackbox` 和 `RecoveryTracker` 都是有状态对象。理解它们时不要只看单个函数，要写出状态和转换条件：

```text
Blackbox:
RECORDING -> POST_FAULT_RECORDING -> SAVING

RecoveryTracker:
无故障 episode -> 故障活动中 -> 拓扑完全恢复 -> 无故障 episode
```

不变量是任何路径都必须成立的条件。例如快照读取失败时，输出对象不能包含半个 Master 加两个 Slave；这就是 Lesson07 和 Lesson17 强调“先构造局部 candidate，成功后一次提交”的原因。

## 5. 错误表达方式

课程按复杂度逐步演进：

- 简单解析函数返回 `bool`。
- 命令执行返回 `CommandResult{exit_code, output}`。
- ESC 读取返回 `RegisterReadResult{success, value, error}`。
- ioctl 边界使用 `IghDeviceError` 保存错误类别、`errno`、操作名和 ABI 数值。
- “可能不存在但不是错误”使用 `std::optional`，例如没有恢复事件。

不要把所有失败都变成异常。设备采样失败在守护进程中是可预期运行情况，显式结果类型更便于限频记录并继续下一周期。

## 6. RAII 与系统资源

C 的典型写法需要记住所有 `close()` 路径。C++ RAII 把资源释放绑定到对象析构：

```cpp
{
    IghMasterDevice device;
    // open + ioctl
} // 离开作用域时自动 close
```

对象禁止拷贝，是因为复制整数 fd 不会复制内核资源所有权。若两个对象都认为自己拥有同一个 fd，就会发生 double close。Lesson17 的设计把这一规则写进类型系统，而不是依靠开发者记忆。

## 7. 建议补学顺序

如果某课读起来吃力，可按以下顺序补充：值与引用 → `struct/class` → 标准容器 → 构造函数 → Lambda/`std::function` → `optional` → RAII/移动语义。每学一个概念，都回到项目中找它解决的具体问题，效果优于孤立背语法。

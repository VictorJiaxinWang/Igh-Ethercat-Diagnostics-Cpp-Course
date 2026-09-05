# Lesson 13：按职责重构工程并封装 ActiveDiagnosis

[上一课](../lesson12/README.md) · [课程总目录](../README.md) · [下一课](../lesson14/README.md)

## 本课位置

Lesson12 功能增多后，所有头文件和源文件堆在同一级目录，模块关系难以识别。本课先重组目录，再引入 `ActiveDiagnosis`，把“对故障边界的哪台设备做主动读取”封装成独立领域对象。

## 学习目标

- 理解按职责而非按文件类型组织大型 C++ 工程。
- 理解稳定 include 路径和 CMake 源文件分组。
- 理解 `ActiveDiagnosis`、`DiagResult` 与已有 ESC reader 的关系。
- 学习组合对象和构造函数注入。

## 新目录结构

```text
include/ethercat_diag/
├── common/          公共领域类型
├── infrastructure/  命令等外部边界
├── monitoring/      采集与周期监控
├── detection/       事件和边界算法
├── recording/       黑匣子
├── esc/             ESC 读取/解码/格式化
├── diagnosis/       主动诊断编排
└── cli/             命令行参数

src/                 与 include 使用相同职责划分
apps/                可执行程序入口
tests/               与模块结构对应
```

这样读者从路径就能判断对象属于哪项职责。`#include "ethercat_diag/esc/..."` 也避免不同模块出现同名头文件时的歧义。CMake 仍构建一个 core 静态库，但用 source list 分组展示组成。

## ActiveDiagnosis 的作用

`BoundaryLocator` 只回答边界在哪里，`EscDiagnosticReader` 只回答指定从站三个寄存器的值。`ActiveDiagnosis` 把两者之间的策略固定下来：

- master index 必须有效。
- boundary 必须有效。
- 两个位置不能为负。
- 读取边界上游的 `last_alive_slave`，不读取已经失联的 `first_lost_slave`。

返回 `DiagResult`，同时保留 master、boundary、可选 sample 和拒绝原因。`attempted()` 表示是否真的执行了寄存器读取，`success()` 表示三项读取是否全部成功；attempted 但不 success 是“部分诊断”，不是“未尝试”。

## 为什么本课还没有自动触发

本课只建立和测试主动诊断能力，主程序仍沿用上一课流程，没有把每个 `SLAVE_LOST` 直接接到它。这是有意的边界：先证明一个组件“给定有效边界能做对”，下一课再设计“什么时候调用它”。把策略和能力同时塞进 main 会难以测试 Cooldown 和重复事件。

## 构建和测试

```bash
cd course/lesson13
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build && ctest --output-on-failure
ctest -R '^active_diagnosis$' --output-on-failure
```

测试使用注入的 `EscRegisterReader` 记录命令，验证总是读取 last alive、使用配置 master、无效边界不执行命令、部分寄存器失败仍保留 sample。

## 阅读顺序

1. `include/ethercat_diag/diagnosis/active_diagnosis.h`
2. `src/diagnosis/active_diagnosis.cpp`
3. `tests/diagnosis/test_active_diagnosis.cpp`
4. 顶层 `CMakeLists.txt`

## 完成标准

能画出 BoundaryLocator → ActiveDiagnosis → EscDiagnosticReader 的关系，并解释 `attempted()` 与 `success()` 的区别。下一课增加 `DiagnosisCoordinator`，把事件、上一帧、边界和主动诊断连接起来。

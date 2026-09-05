# 从 C 到 C++：IgH EtherCAT 独立诊断守护进程实战

这套课程不是把一个完成品一次性交给读者，而是保留项目从最小 C++ 程序到可部署诊断守护进程的演进过程。每个 `lessonXX` 都是一个能够单独编译、运行和测试的阶段；连续阅读时，可以看到需求如何逐步转化为数据结构、模块边界、测试和部署方案。

最终目标是在 RK3588 Linux 板卡上实现一个独立于运动控制业务的 IgH EtherCAT 诊断进程。它不修改现有 HAL、不参与 PDO 实时周期，也不会第二次调用 `ecrt_request_master()` 抢占已经由 HAL 使用的 Master。它以 1 Hz 旁路采集网络状态，识别掉站和恢复，保存故障前后快照，定位故障边界，并在故障发生后读取 ESC 寄存器。最终版本使用 ioctl 直接访问 IgH 内核模块，检测端口错误增量，融合网络、边界和 ESC 证据给出可解释的根因判断，并通过独立 C++ Web 服务把状态、故障位置和恢复步骤展示给现场测试人员。

## 适合谁

- 有 C 语言基础、第一次系统学习现代 C++ 的嵌入式开发者。
- 使用 IgH EtherCAT Master，希望增加旁路诊断能力的工程师。
- 想学习如何把一个脚本原型逐步演进为可测试、可部署 C++ 服务的读者。

不要求提前掌握类、Lambda、CMake 或单元测试。建议已经会在 Linux 中使用 SSH、编辑文件和执行基础命令。

## 学习环境

课程实际验证环境如下：

| 项目 | 环境 |
| --- | --- |
| 开发板 | RK3588，AArch64 |
| 系统 | Debian GNU/Linux 11 (bullseye) |
| 内核 | 5.10.161 |
| 编译器 | GCC/G++ 10.2.1 |
| CMake | 3.18.4 |
| IgH Master | 1.6.3，板卡运行时 ioctl magic 32 |
| 设备节点 | `/dev/EtherCAT0`，`root:ethercat`，权限 `0660` |

完整准备步骤见 [开发与板卡环境](docs/DEVELOPMENT_ENVIRONMENT.md)。

## 课程路线

| 课程 | 主要内容 | 项目里程碑 |
| --- | --- | --- |
| [Lesson 01](lesson01/README.md) | 编译并运行第一个 C++17 程序 | 建立工具链 |
| [Lesson 02](lesson02/README.md) | `struct`、`enum class`、`vector` 和网络快照 | 定义数据模型 |
| [Lesson 03](lesson03/README.md) | `popen/fgets/pclose` 与命令执行封装 | 获得 IgH 原始输出 |
| [Lesson 04](lesson04/README.md) | 解析 `ethercat master` | V0.1 Master 信息 |
| [Lesson 05](lesson05/README.md) | 解析 `ethercat slaves` | V0.2 Slave 信息 |
| [Lesson 06](lesson06/README.md) | CMake、静态库和 CTest | 建立工程化构建 |
| [Lesson 07](lesson07/README.md) | `EthercatReader` 与原子快照 | V0.3 `NetworkSnapshot` |
| [Lesson 08](lesson08/README.md) | 1 Hz 监控循环、回调和信号 | V0.4 Monitor |
| [Lesson 09](lesson09/README.md) | 前后快照比较与故障事件 | V0.5/V0.6 失站检测 |
| [Lesson 10](lesson10/README.md) | 环形缓冲和 JSONL 黑匣子 | V0.8/V0.9 历史落盘 |
| [Lesson 11](lesson11/README.md) | 基于拓扑前缀定位断点 | V0.7 故障边界 |
| [Lesson 12](lesson12/README.md) | ESC 寄存器读取、位域解码、探针 CLI | V1.0 主动读取基础 |
| [Lesson 13](lesson13/README.md) | 按职责重组目录，封装 `ActiveDiagnosis` | 主动诊断模块化 |
| [Lesson 14](lesson14/README.md) | `DiagnosisCoordinator`、Burst、Cooldown | 故障触发主动诊断 |
| [Lesson 15](lesson15/README.md) | 故障 episode 与恢复事件 | V1.1 自动识别恢复 |
| [Lesson 16](lesson16/README.md) | systemd、日志和优雅退出 | V1.2 开机自启动 |
| [Lesson 17](lesson17/README.md) | IgH ioctl、ABI、后端迁移验证 | V2.0 去除生产 shell |
| [Lesson 18](lesson18/README.md) | 读取并解码 ESC 端口错误计数器 | V2.1 原始端口证据 |
| [Lesson 19](lesson19/README.md) | 端口错误增量检测与事件集成 | V2.1 Port Error |
| [Lesson 20](lesson20/README.md) | 构建可解释的根因证据层 | 根因分析输入模型 |
| [Lesson 21](lesson21/README.md) | 根因规则、置信度和解释信息 | V2.2 Root Cause |
| [Lesson 22](lesson22/README.md) | 规则权重标定与故障矩阵 | V2.2 可验证标定 |
| [Lesson 23](lesson23/README.md) | 原子状态快照与追加式事件流 | 面向 Web 的数据出口 |
| [Lesson 24](lesson24/README.md) | C++ HTTP 服务、拓扑页面和恢复指导 | V3.0 Web UI |

概念查阅入口：

- [C++17 知识地图](docs/CPP_CONCEPT_MAP.md)
- [诊断系统总体架构](docs/IGH_DIAGNOSTIC_ARCHITECTURE.md)
- [最终系统架构](docs/FINAL_ARCHITECTURE.md)
- [课程与版本完成情况](docs/PROJECT_PROGRESS.md)
- [测试设计与 GDB 调试](docs/TESTING_AND_DEBUGGING.md)
- [后续课程编写规范](docs/LESSON_AUTHORING_GUIDE.md)

## 推荐学习方法

1. 按顺序进入每个课程目录，先读 README 的目标和背景，不要先看答案。
2. 打开 README 指出的头文件，先理解接口，再阅读 `.cpp` 实现。
3. 亲自编译和运行；从 Lesson06 开始务必执行 CTest。
4. 修改一个输入或故意制造一个错误，观察测试或 GDB 如何帮助定位。
5. 完成每课末尾检查表后再进入下一课。

早期课程保留当时的简单写法，因为它们承担教学作用；不要用 Lesson17 的成熟标准反过来否定 Lesson03 的原型。真正重要的是理解每一步为什么出现，以及下一步解决了它的什么局限。课程实现顺序也不完全等同于版本号排序，例如黑匣子先于边界定位完成；表格中的版本号表示功能里程碑，不表示目录必须按版本号重新排列。

## 构建规则

Lesson01～05 直接用 `g++`，每课 README 给出完整命令。Lesson06～24 使用统一方式：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build && ctest --output-on-failure
```

真实访问 EtherCAT 的示例要求 IgH 服务已经运行，并且当前用户能读取 `/dev/EtherCAT0` 或执行 `ethercat` 工具。单元测试多数使用依赖注入构造假数据，不要求实际从站在线。

## 课程完成边界

课程已完成 Lesson01～24，覆盖 V0.1～V3.0。真实拔线、恢复和 ioctl 后端已经在 RK3588 板卡上验证；根因规则通过合成故障矩阵验证，部署到不同网络后仍应结合真实故障样本校准权重。

Lesson23 定义 `latest_status.json` 和 `events.jsonl` 数据边界；Lesson24 使用独立的 `ethercat_diag_web` 读取这些文件，提供局域网只读 Dashboard。Web 页面不会控制从站或 Master，诊断守护进程仍保持小而稳定。

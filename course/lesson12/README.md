# Lesson 12：读取并解码 ESC 诊断寄存器

[上一课](../lesson11/README.md) · [课程总目录](../README.md) · [下一课](../lesson13/README.md)

## 本课位置

前面的模块只能根据 IgH 汇总状态推断故障。本课建立独立诊断探针，通过 `ethercat reg_read` 主动读取 EtherCAT Slave Controller（ESC）寄存器，并把原始 16 位数值分层转换为可读信息，为 V1.0 奠定基础。

## 学习目标

- 理解 ESC、DL Status、AL Status 和 AL Status Code 的角色。
- 学会构建安全命令、解析十六进制/十进制双值输出。
- 掌握位掩码、移位、`std::array` 和无符号整数。
- 理解“读取、解码、格式化、CLI”分层。
- 学会使用表驱动测试和 GDB 定位断言失败。

## ESC 与三个寄存器

ESC 是从站中处理 EtherCAT 帧和链路状态的控制器。本课读取：

| 地址 | 名称 | 用途 |
| --- | --- | --- |
| `0x0110` | DL Status | PDI、watchdog、增强链路检测、4 个端口的物理链路/loop/通信状态 |
| `0x0130` | AL Status | INIT/PREOP/BOOT/SAFEOP/OP，以及 error、device-id-loaded、warning 位 |
| `0x0134` | AL Status Code | AL 状态码及可读描述 |

寄存器值只是证据。`0x0134 == 0` 表示没有 AL 错误码，但不能据此断言物理链路一定正常；要结合 DL 状态和当前 AL 标志。

## 分层结构

```text
CLI 参数
  -> EscDiagnosticReader（一次读取三个地址）
       -> EscRegisterReader（执行/校验一次 uint16 reg_read）
  -> decodeDlStatus / decodeAlStatus / decodeAlStatusCode
  -> diagnostic_formatter
  -> 终端输出
```

拆层的好处是 decoder 只接受整数，可以在没有开发板时完整测试；reader 只关心 I/O 成功与数值；formatter 不决定硬件含义。

## `EscRegisterReader`

它先拒绝负 master/slave 和空 executor，再生成固定格式命令：

```text
ethercat reg_read -m 0 -p 3 -t uint16 0x0110
```

IgH 工具可能输出 `0x5613 22035`，即同一值的十六进制和十进制表示。实现允许一个或两个 token；两个都存在时必须数值一致，结果还必须不超过 `uint16_t`。`std::stoul` 的异常被转换为显式失败结果，且必须检查 `consumed == text.size()`，避免接受尾随垃圾。

## 位域解码

位域必须使用掩码，而不是把整个寄存器强转成结构体位域，因为 C++ 位域布局与端序具有实现相关性。

DL Status 中端口位不是连续的同一种含义：

```cpp
physical_link = raw & (1 << (4 + port));
loop_closed = raw & (1 << (8 + 2 * port));
communication = raw & (1 << (9 + 2 * port));
```

所谓“独立端口位测试”，是每次只置一个端口的一个 bit，并断言只有对应字段变化。若只用真实值 `0x5613`，多个 bit 同时为 1，即使 port 索引公式写错也可能碰巧通过。

AL Status 低 4 位映射状态，`0x10/0x20/0x40` 分别映射 error、explicit device ID loaded 和 warning。本课把显示名称改为 `explicit_device_id_loaded`，因为原来的 `device_id_valid` 容易被误解为设备身份校验结果；该 bit 实际只表示显式 Device ID 是否已经加载。

## 构建、测试与真实读取

```bash
cd course/lesson12
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build && ctest --output-on-failure
cd ..
./build/esc_diagnostic_probe 0 3
echo $?
```

完整读取返回 0；任一寄存器失败返回 1；CLI 参数错误返回 2。若普通用户失败而 `sudo` 成功，先检查 `ethercat` 组和设备权限，而不是在程序里硬编码 sudo。

## GDB：断言失败怎么读

若停在 `__assert_fail` 且提示 `assert.c: No such file or directory`，系统不是在寻找项目文件，而是已经进入 libc 的断言实现。执行：

```text
backtrace
frame 1
print info.description
print test_case.expected_description
```

若提示被测函数没有行号，重新用 Debug 配置和 `-g` 编译，确认调试的是 `build/` 中最新目标。

## 测试重点

- 三个寄存器都成功、中间失败但其余仍保留。
- 负索引、命令失败、空输出、三个 token、非法数、双值不一致、uint16 溢出。
- 每个 DL 端口的 physical/loop/communication 位独立测试。
- 所有 AL 状态、未知状态和三个标志位。
- 已知/未知 AL Code，以及 error/warning/非活动上下文。
- CLI 缺参、负数、尾随字符和整数溢出。

## 完成标准

能够从 `0x5613` 手工说明主要 DL 字段，解释为什么 `0x0134` 要结合 `0x0130`，并能独立定位一项表驱动用例失败。下一课整理工程目录，并把对边界从站的三次读取封装为 `ActiveDiagnosis`。

# Lesson 18：读取 ESC 端口错误计数器

本课开始实现版本 V2.1 的 Port Error 功能。Lesson17 已经去除了生产路径中的 shell，通过 IgH ioctl 获取网络快照和基础 ESC 状态；本课继续复用同一条 ioctl 通道，一次读取 ESC 的端口错误寄存器，并把原始字节解析成四个端口的诊断计数。

本课只解决“可靠读取当前累计值”。计数变化检测、事件生成以及与主动诊断的集成留到 Lesson19 完成。

## 1. 学习目标

完成本课后，应当能够理解：

- ESC 端口错误计数器能提供哪些链路层证据；
- 如何通过 `EC_IOCTL_SLAVE_REG_READ` 一次读取连续寄存器；
- 为什么批量读取比逐字节调用 ioctl 更合适；
- `std::vector` 与 `std::array` 分别适合表达什么数据；
- 如何把硬件寄存器布局隔离在纯解析模块中；
- 为什么“计数器非零”不能直接等同于“当前发生故障”。

## 2. 背景知识

EtherCAT Slave Controller（ESC）为每个通信端口维护若干错误计数器。它们能帮助诊断接插件松动、网线质量、电磁干扰以及链路反复断开等问题。

本课读取 `0x0300～0x0313` 共 20 字节：

| 地址范围 | 长度 | 含义 |
| --- | ---: | --- |
| `0x0300～0x0307` | 8 字节 | Port 0～3 的 Invalid Frame 与 Physical RX Error，每端口两个字节 |
| `0x0308～0x030B` | 4 字节 | Port 0～3 的 Forwarded RX Error |
| `0x030C～0x030F` | 4 字节 | ECAT/PDI 相关字段，本课读取但暂不解释 |
| `0x0310～0x0313` | 4 字节 | Port 0～3 的 Lost Link Counter |

以端口 `p` 为例，其字节偏移为：

```text
invalid_frame      = bytes[p * 2]
rx_error           = bytes[p * 2 + 1]
forwarded_rx_error = bytes[8 + p]
lost_link          = bytes[16 + p]
```

这些计数器有三个重要特性：

1. 它们是累计值，可能包含程序启动前发生的历史错误。
2. 典型 ESC 中 8 位计数器增长到 `255` 后饱和，并不会从 `255` 回绕到 `0`。
3. 写入计数器寄存器会将其清零。诊断程序必须保持只读，不能破坏现场证据。

另外，`rx_error` 不应简单命名成“CRC 错误”。不同物理层下，它可能表示 Ethernet `RX_ER`，也可能表示 E-Bus Manchester 编码错误；同一个坏帧还可能同时增加多个计数器。V2.1 先如实记录硬件数据，V2.2 才进行根因推断。

## 3. 设计结构

```text
/dev/EtherCAT0
      |
      v
IghMasterDevice
      |
      v
IoctlEscRegisterReader::readBlock()
      |  RegisterBlockReadResult
      v
decodePortErrorCounters()
      |  PortErrorCounters
      v
formatPortErrorCounters()
      |
      v
esc_diagnostic_probe
```

各模块只承担一种职责：

- `IoctlEscRegisterReader`：参数检查、打开设备、ABI 校验和 ioctl 调用，不理解寄存器含义。
- `port_error_decoder`：只负责从 20 个字节中提取端口计数，不访问硬件。
- `port_error_formatter`：把结构化计数器变成人可读文本。
- `esc_diagnostic_probe`：编排读取、解析与输出。

这种分层使解析器和格式化器可以脱离 EtherCAT 板卡进行单元测试。

## 4. 为什么使用一次批量读取

逐个计数器读取需要多次打开设备和多次 ioctl，调用开销更大，而且不同字节来自不同时间点。读取连续的 20 字节只需要一次 `EC_IOCTL_SLAVE_REG_READ`，获得的值在时间上更接近同一个快照。

`readBlock()` 返回 `RegisterBlockReadResult`：

- `success` 表示 ioctl 是否成功；
- `bytes` 保存原始字节，读取失败时为空；
- `error` 保存可诊断的错误信息。

动态长度的原始输入使用 `std::vector<std::uint8_t>`；确定只有四个端口的解析结果使用 `std::array<PortErrorCounter, 4>`。这是 C++ 中“运行时大小”和“编译期固定大小”的典型区别。

格式化时必须把 `std::uint8_t` 转换成较大的整数类型。很多实现把 `uint8_t` 定义成字符类型，直接输出可能显示字符而不是十进制数字。

## 5. 关键文件

```text
include/ethercat_diag/esc/ioctl_esc_register_reader.h
src/esc/ioctl_esc_register_reader.cpp
include/ethercat_diag/esc/port_error_decoder.h
src/esc/port_error_decoder.cpp
include/ethercat_diag/esc/port_error_formatter.h
src/esc/port_error_formatter.cpp
apps/esc_diagnostic_probe.cpp
tests/esc/test_ioctl_esc_register_reader.cpp
tests/esc/test_port_error_decoder.cpp
tests/esc/test_port_error_formatter.cpp
```

## 6. 编译与自动测试

```bash
cd course/lesson18
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
cd build
ctest --output-on-failure
```

本课采用测试驱动开发：

- 批量读取测试检查 ioctl 地址、长度、Slave position 以及原始字节顺序；
- 解析测试使用人工构造的 20 字节数据，独立验证四个端口的每一个偏移；
- 格式化测试覆盖零值、普通值和饱和值 `255`。

## 7. 板端运行

读取 Master 0、Slave 3：

```bash
./build/esc_diagnostic_probe 0 3
```

新增输出类似：

```text
Port Error Counters [0x0300..0x0313]: raw cumulative values
Port 0: invalid_frame=0, rx_error=0, forwarded_rx_error=0, lost_link=1
Port 1: invalid_frame=0, rx_error=0, forwarded_rx_error=0, lost_link=1
Port 2: invalid_frame=0, rx_error=0, forwarded_rx_error=0, lost_link=0
Port 3: invalid_frame=0, rx_error=0, forwarded_rx_error=0, lost_link=0
```

程序需要拥有 `/dev/EtherCAT0` 的访问权限。如果普通用户没有权限，应检查设备节点所属组和当前 SSH 会话的补充组，而不是把 `sudo` 固化进程序。

## 8. 如何解释结果

- `invalid_frame` 增长：ESC 收到了无效帧，但不能仅凭这一项确定是 CRC、长度还是物理层问题。
- `rx_error` 增长：物理接收层报告错误，应重点检查线缆、接插件和干扰。
- `forwarded_rx_error` 增长：错误帧从其他端口转发而来，故障源可能在上游。
- `lost_link` 增长：该端口发生过链路丢失事件。

当前值非零只说明“历史上发生过”。例如启动时读到 `lost_link=1`，如果随后一直保持为 1，就不应每秒重复报警。Lesson19 将保存上一份样本并计算增量，只有计数发生变化时才生成新事件。

## 9. 建议练习

1. 修改解析测试中的某一个偏移，观察哪个断言能发现错误。
2. 去掉格式化器中的整数转换，观察 `uint8_t` 输出为何异常。
3. 分别读取四个真实从站，比较各端口的累计值。
4. 记录拔线前后的输出，手工计算 `lost_link` 的变化量。

完成这些练习后，即可进入 Lesson19：Port Error 增量检测与事件集成，并完成 V2.1。

## 10. 参考资料

- Beckhoff, *EtherCAT Slave Controller Register Description*, Section `0x0300～0x0313`
- Beckhoff, *EtherCAT Slave Controller Technology*
- IgH EtherCAT Master 1.6.3 ioctl ABI headers

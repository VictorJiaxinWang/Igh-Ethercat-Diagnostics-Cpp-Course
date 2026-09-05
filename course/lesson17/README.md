# Lesson 17：用 ioctl 直接访问 IgH Master（V2.0）

[上一课](../lesson16/README.md) · [课程总目录](../README.md)

## 本课位置

Lesson03～16 使用 `ethercat` CLI 快速建立并验证了全部诊断行为。V2.0 保留上层领域模型和算法，将网络快照及 ESC 读取替换为 `/dev/EtherCATN` ioctl，使生产守护进程不再创建 shell 子进程。

## 学习目标

- 理解系统调用、字符设备、文件描述符和 ioctl。
- 理解用户态/内核态 ABI 为什么必须严格匹配。
- 掌握 RAII、删除拷贝、依赖注入和结构化错误。
- 理解后端替换、原子快照和三次夹心对比。
- 学会把迁移工具与生产依赖在链接层隔离。

## ioctl 是什么

`ioctl(fd, request, argument)` 是 Linux 系统调用，用于对设备执行普通 `read/write` 无法统一表达的控制或查询。IgH Master 暴露 `/dev/EtherCAT0` 字符设备；request 指定读取模块、Master、Slave 或 ESC 寄存器，argument 指向与驱动约定的结构体。

与 shell 路径相比：

```text
旧：程序 -> popen -> /bin/sh -> ethercat CLI -> ioctl -> 驱动
新：程序 ---------------------------------> ioctl -> 驱动
```

新路径减少进程创建、文本解析、PATH 和 CLI 输出格式依赖。但 ioctl 结构是二进制 ABI，字段大小、偏移或 request number 错误会造成严重误读，因此实现成本更高。

## 本板 ABI 的特殊情况

工程导入官方 IgH 1.6.3 ioctl 数据结构，官方头文件的 `EC_IOCTL_VERSION_MAGIC` 为 37。当前 MagicLab RK3588 驱动和 `/bin/ethercat` 虽然报告 1.6.3，却实际使用 magic 32；通过模块返回值、工具反汇编/DWARF、request number、结构大小和关键字段偏移确认：布局与官方 1.6.3 相同，只有运行时 magic 保留为 32。

因此第三方头文件保持原样，项目自己的 `igh_ioctl_abi.h` 声明运行时 magic 32。`IghMasterDevice` 每次打开后先执行 `EC_IOCTL_MODULE`，不匹配就停止读取。移植到其他驱动时不能直接照抄 32，必须重新核对 ABI。

## 总体结构

```text
/dev/EtherCATN
      |
      +-- IghMasterDevice
      |      open + ABI validation + ioctl + close
      |
      +-- IoctlSnapshotReader --> NetworkSnapshot --> Monitor
      |
      +-- IoctlEscRegisterReader --> EscDiagnosticReader
                                           |
                                           v
                                    ActiveDiagnosis
```

生产 `ethercat_diag_core` 只包含 ioctl 后端。旧 `command_runner`、parser、`EthercatReader` 和 shell ESC reader 位于 `ethercat_diag_shell_backend`，只供回归测试和 `snapshot_backend_compare` 使用，不链接进两个生产程序。

## `IghMasterDevice` 与 RAII

该对象拥有一个 fd：根据 master index 生成 `/dev/EtherCATN`，按只读或读写方式打开，验证 ABI，封装 EINTR 重试和 `errno` 保存，析构时自动 close。

拷贝构造和拷贝赋值被删除，因为复制整数 fd 会造成所有权不清和 double close。每次高层读取临时创建一个 device，使驱动/设备节点恢复后下一周期可重新打开，也避免长期保存失效 fd。

快照使用 `O_RDONLY`；IgH 的 ESC register ioctl 要求 `O_RDWR`。以读写方式打开是接口权限要求，本实现只发起寄存器读取请求。

## 快照映射与原子性

`IoctlSnapshotReader` 先读取 `ec_ioctl_master_t`，检查从站数量能否表示为 `int`，再按 position 读取每个 `ec_ioctl_slave_t`。它负责 phase、link、AL state、error、alias/relative position 和空名称回退映射。

任一 Slave ioctl 失败时返回失败，不能交出半个 vector。完整 candidate 成功后才移动到结果。`applySnapshotReadResult()` 再把详细结果适配为旧 `Monitor::SnapshotReader` 的 bool 接口，使 Monitor、EventDetector、Blackbox 和 RecoveryTracker 无需修改。

## ESC 寄存器读取

`IoctlEscRegisterReader` 构造 `ec_ioctl_slave_reg_t`，提供两字节缓冲区并发送 `EC_IOCTL_SLAVE_REG_READ`。EtherCAT 数据为小端，显式解码：

```cpp
value = data[0] | (data[1] << 8);
```

`EscDiagnosticReader` 保留统一 callable 边界，默认生产构造使用 ioctl；旧 shell 构造适配器放在单独迁移库中。上层 decoder 和诊断策略因此保持不变。

## 三次夹心对比

连续系统状态可能在两种后端读取之间变化，直接比较会产生假 mismatch。迁移工具每个样本执行：

```text
ioctl_before -> shell_snapshot -> ioctl_after
```

若 before 与 after 不同，记为 unstable；只有两者稳定时才比较 shell 与 ioctl。时间戳被忽略，其他 Master/Slave 字段、数量和顺序全部比较。

```bash
./build/snapshot_backend_compare 0 100
```

本板稳定结果为：

```text
matched=100 mismatched=0 unstable=0
```

## 构建和自动测试

```bash
cd course/lesson17
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
cd build && ctest --output-on-failure
```

当前结果为 30/30，Release 编译警告为 0。测试覆盖 ABI 常量/request/结构偏移、open flags、errno、EINTR、fd 关闭、Master/Slave 映射、中途失败原子性、小端 ESC 解码和生产适配。

测试目标使用 `-UNDEBUG`，避免 Release 定义 `NDEBUG` 后移除 `assert()`，否则测试可能表面通过并产生未使用变量警告。

## 运行和部署

```bash
./build/ethercat_diag_demo
./build/esc_diagnostic_probe 0 3
```

当前用户必须对 `/dev/EtherCAT0` 有相应权限。本板通过 `ethercat` 组授权，修改组成员后需要退出并重新登录 SSH。

```bash
sudo cmake --install build --prefix /usr/local
sudo systemctl daemon-reload
sudo systemctl restart igh-ethercat-diagnostics.service
systemctl status igh-ethercat-diagnostics.service --no-pager
```

## 实机验收结果

- Debug/Release 均 30/30 测试通过。
- 100 个稳定快照全部匹配。
- Slave3 的 shell/ioctl 值一致：`0x0110=0x5613`、`0x0130=0x0002`、`0x0134=0x0000`。
- 生产二进制没有 `popen/system/fork/exec*` 或旧 reader 符号。
- systemd 使用 V2.0 Release 正常运行。
- 真实拔线、主动诊断和恢复效果与 shell 版本一致。

详细 ABI 依据见 `docs/V2.0_DESIGN.md`，第三方许可见 `THIRD_PARTY_NOTICES.md`，验收记录见 `docs/V2.0_ACCEPTANCE.md`。

## 常见问题

- `Permission denied`：检查 `id`、设备 group/mode 和新 SSH 会话。
- ABI mismatch：停止使用，核对实际驱动头文件，不能只改 magic 强行通过。
- `ENOTTY`：request 与驱动不兼容或设备不支持。
- `No tests were found`：进入 build 目录运行 CTest。
- Make 报未来时间：板卡无 RTC/NTP，先校时或对刚传输文件 `touch`。

## 完成标准与下一步

读者应能解释为什么 ioctl 更轻但 ABI 风险更高，能画出后端替换边界，并完成编译、30 项测试、真实 probe 和一次拔线恢复。下一阶段 V2.1 将读取 ESC 端口错误计数（CRC/Lost Link），再由 V2.2 把多类证据组合为根因分析。

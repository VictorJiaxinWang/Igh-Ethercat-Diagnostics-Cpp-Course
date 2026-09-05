# IgH EtherCAT 诊断系统总体架构

## 1. 为什么需要独立诊断进程

运动控制程序关心实时周期和控制结果，不适合承担大量日志、历史保存和主动排障。独立诊断进程以较低频率旁路观察 IgH Master，既不参与 PDO 实时控制，也不改变业务状态。它的职责是回答四个问题：现在网络怎样、刚才发生了什么、故障大概在哪里、恢复用了多久。

这里“独立”的含义是独立 Linux 用户态进程，而不是第二个 EtherCAT 实时 Master Application。现有 HAL 已通过 `ecrt_request_master(0)` 拥有主站并维持 PDO 周期；诊断程序绝不能再次请求同一 Master。它只通过 IgH 提供的 CLI 或 `/dev/EtherCAT0` 管理接口观察状态，从而保持 HAL 代码和实时路径不变。

## 2. 最终数据流

```text
IgH 内核模块 /dev/EtherCAT0
          |
          v
IghMasterDevice -- ABI 校验、open/ioctl/close、结构化错误
          |
          +--> IoctlSnapshotReader --> NetworkSnapshot
          |                              |
          |                              v
          |                           Monitor (1 Hz)
          |                              |
          |             +----------------+----------------+
          |             |                |                |
          |       EventDetector       Blackbox      RecoveryTracker
          |             |                |                |
          |             v                v                v
          |        FaultEvent         JSONL         RecoveryEvent
          |             |
          |             v
          |    DiagnosisCoordinator -- BoundaryLocator
          |             |
          +-------------+--> ActiveDiagnosis
                                |
                                v
                     IoctlEscRegisterReader
                  0x0110 / 0x0130 / 0x0134
```

## 3. 领域数据

`NetworkSnapshot` 是系统中最重要的数据契约：

- `MasterSnapshot`：主站阶段、是否 active、物理链路、从站数、主站编号和时间戳。
- `SlaveSnapshot`：绝对位置、alias、相对位置、AL 状态、错误标志、在线状态和名称。
- `FaultEvent`：两帧之间发生的离散变化。
- `RecoveryEvent`：一次故障 episode 从开始到拓扑恢复的总结。

上层模块只依赖这些领域类型，不依赖 shell 输出或 ioctl 原始结构。这使 Lesson17 能替换采集层而不重写事件、黑匣子和恢复算法。

## 4. 模块职责

### infrastructure

与操作系统或外部执行环境交互。早期的 `CommandRunner` 调用命令；V2.0 的 `IghMasterDevice` 管理字符设备和 ABI。该层不做故障业务判断。

### monitoring

产生快照并按固定周期分发。`Monitor` 不知道 EtherCAT 细节，只通过 `SnapshotReader` 和 `SnapshotHandler` 回调连接上下游。

### detection

比较状态并形成事件。`EventDetector` 识别变化，`BoundaryLocator` 计算最后在线和第一个丢失从站，`RecoveryTracker` 管理跨多帧的故障 episode。

### recording

保存故障上下文。`Blackbox` 保留故障前固定容量的环形历史，触发后继续收集若干帧，再写成逐行 JSON，便于流式处理和损坏隔离。

### esc

读取并解释 EtherCAT Slave Controller 寄存器。读取、解码和格式化分开，使位运算可以不依赖硬件测试。

### diagnosis

把事件、边界和 ESC 读取编排成一次主动诊断。`ActiveDiagnosis` 负责“读取谁”，`DiagnosisCoordinator` 负责“何时读取”，Cooldown 防止同一故障抖动导致重复突发读取。

### cli/apps/packaging

CLI 解析用户输入；`apps` 完成对象组装；systemd 单元负责操作系统生命周期。业务类不应直接依赖 systemd。

## 5. 故障时序

```text
t0 正常快照：4 个从站
t1 掉线快照：2 个从站
   EventDetector -> SLAVE_COUNT_CHANGED、SLAVE_LOST
   Blackbox -> 锁定触发事件，继续记录故障后窗口
   BoundaryLocator -> Slave1 <-> Slave2
   DiagnosisCoordinator -> 对 Slave1 发起一组 ESC 读取
t2 故障持续：Cooldown 内不重复主动诊断
t3 拓扑恢复：4 个原位置全部再次出现
   RecoveryTracker -> RecoveryEvent(duration, recovered_positions)
   DiagnosisCoordinator -> 清除 Cooldown，为下一次独立故障准备
```

这里的 Burst 指一次诊断连续读取多个相关寄存器；Cooldown 指两次诊断突发之间的抑制时间。Burst 提供同一时刻附近的证据，Cooldown 控制开销和日志噪声。恢复事件不是 Cooldown 本身，但恢复后重置 Cooldown，使下一次故障可立即诊断。

## 6. shell 到 ioctl 的迁移

shell 后端容易验证和快速开发，因此适合 Lesson03～16；缺点是每次采样创建子进程、解析展示文本、依赖 PATH/权限和命令版本。ioctl 直接读取内核结构，延迟和依赖更可控，但必须严格匹配 ABI。

Lesson17 保留 `ethercat_diag_shell_backend` 仅用于迁移比较。生产 `ethercat_diag_core` 不链接命令执行器。三次读取法用 ioctl-before、shell、ioctl-after 排除采样期间拓扑变化，然后才判断两个后端的数据是否一致。

## 7. 当前边界与后续方向

当前版本有意保持单线程：1 Hz 采集、事件、黑匣子和主动诊断在同一控制流中完成，先保证行为正确和状态关系清楚。只有当 ESC 批量读取、磁盘写入或 Web 服务确实造成可测阻塞时，才考虑 recorder thread 或 API thread，并用有界队列明确跨线程所有权。

V2.0 已识别拓扑、状态、边界、基础 ESC 状态和恢复，但还没有持续读取每个端口的 CRC/Lost Link 计数，也没有将多种证据归纳为明确根因。V2.1 和 V2.2 应继续保持相同原则：先把原始证据映射为稳定数据类型，再检测变化，最后做根因推断；不要把寄存器读取、策略和输出全部塞进一个类。

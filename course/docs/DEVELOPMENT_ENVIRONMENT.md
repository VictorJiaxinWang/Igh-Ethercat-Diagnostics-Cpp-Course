# 开发与板卡环境

## 1. 主机、开发板与 SSH

代码实际运行在 RK3588 开发板：

```bash
ssh <user>@<RK3588-IP>
cd course
```

SSH 只提供远程终端。`g++`、CMake、程序和 EtherCAT 设备都在开发板侧；Windows 主机主要承担编辑与连接作用。判断当前位于哪台机器，可执行 `hostname`、`pwd` 和 `uname -m`。

## 2. 已验证的软件版本

```text
Architecture : aarch64
OS           : Debian GNU/Linux 11 (bullseye)
Kernel       : 5.10.161
G++          : 10.2.1
CMake        : 3.18.4
IgH Master   : 1.6.3
```

检查命令：

```bash
uname -m
uname -r
g++ --version
cmake --version
ethercat version
```

G++ 10.2.1 完整支持本课程使用的 C++17 功能。编译命令始终打开严格警告：

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -O0 -g source.cpp -o program
```

`-O0 -g` 适合学习和 GDB 调试；发布构建使用 CMake 的 `Release` 配置。

## 3. IgH Master 与设备节点

先确认主站和拓扑：

```bash
sudo systemctl status ethercat.service --no-pager
ethercat master -m 0
ethercat slaves -m 0
ls -l /dev/EtherCAT0
```

本板的设备节点为：

```text
crw-rw---- root ethercat /dev/EtherCAT0
```

普通用户要直接执行 Lesson17 ioctl 程序，应属于 `ethercat` 组：

```bash
sudo usermod -aG ethercat eame
```

修改补充组后必须完全退出 SSH 再重新连接。可用以下命令确认新会话已经生效：

```bash
id
test -r /dev/EtherCAT0 && echo readable
test -w /dev/EtherCAT0 && echo writable
```

如果仍然只能使用 `sudo`，依次检查当前会话的组、设备节点所属组、udev 规则是否在驱动重新加载后覆盖权限。

## 4. 时间问题

板卡没有 RTC 纽扣电池且不能访问 NTP，因此断电或重启后墙上时间会丢失。可临时设置：

```bash
sudo timedatectl set-ntp false
sudo date -s '2026-09-04 10:30:00'
date
```

该设置写入的是运行中的系统时钟，没有可供掉电保持的 RTC 时，重启后不会自动保留。诊断程序内部的采样间隔应使用 `std::chrono::steady_clock`，因为它不受手动校时影响；日志时间和文件名仍可能受系统墙上时间影响。正式部署建议提供可达的局域网 NTP、外接 RTC，或在启动阶段由上位机校时。

如果源码文件时间晚于板卡当前时间，Make 可能报告 clock skew。同步时间最好；仅为继续构建也可对已传输的文件执行 `touch`，但这不能替代可靠的系统校时方案。

## 5. 常用工具

```bash
# 查看目录
find . -maxdepth 2 -type f

# 搜索代码；板卡未安装 rg 时使用 grep
grep -R "symbol" include src tests

# GDB
gdb ./build/ethercat_diag_demo

# systemd 日志
sudo journalctl -fu igh-ethercat-diagnostics.service
```

板卡当前无法稳定访问配置的软件源，因此安装新包可能失败。课程核心不依赖联网；第三方 IgH ABI 头文件已经固定在 Lesson17 的 `third_party` 中。

## 6. 安全边界

- 读取 `ethercat master/slaves` 一般是只读操作。
- `reg_read` 和 Lesson17 的寄存器读取使用写方式打开设备，是 IgH ioctl 接口要求，不等于修改寄存器。
- 不要在不理解地址、长度和从站目标时执行寄存器写操作。
- systemd 部署会修改 `/usr/local/bin` 和 `/usr/local/lib/systemd/system`，应先完成测试。

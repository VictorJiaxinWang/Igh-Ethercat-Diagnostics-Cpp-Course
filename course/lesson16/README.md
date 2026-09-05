# Lesson 16：使用 systemd 部署诊断守护进程

[上一课](../lesson15/README.md) · [课程总目录](../README.md) · [下一课](../lesson17/README.md)

## 本课位置

V1.1 已具备完整业务功能，但手工 SSH 启动的程序会随终端结束，系统重启后也不会自动回来。本课完成 V1.2：定义安装布局和 systemd unit，让 Linux PID 1 管理进程生命周期与日志。

## 学习目标

- 理解 systemd、unit、service、enable 和 start 的区别。
- 理解 `systemctl restart` 背后的停止/启动过程。
- 理解 stdout 缓冲在服务环境中的变化。
- 学会测试 unit 内容、语法和安装布局。

## systemd 背景

systemd 是本系统的 init 系统和服务管理器，PID 为 1。它根据 unit 文件构建依赖关系、创建运行环境、启动进程、接收退出状态并决定是否重启。`systemctl` 是客户端，通过 systemd 的管理接口发出命令，不会自己长期托管业务程序。

```text
systemctl restart service
    -> systemd 向旧 MainPID 发送 SIGTERM
    -> 程序信号处理器设置 stop_requested
    -> Monitor 退出、对象析构、进程结束
    -> systemd 按 unit 重新执行 ExecStart
    -> 新进程成为 MainPID
```

`enable` 创建开机目标需要的链接，决定以后启动时是否自动拉起；`start` 只影响当前系统；`enable --now` 同时完成两者。

## unit 逐项解释

- `Requires=ethercat.service`：EtherCAT 主站启动失败/停止时影响诊断服务。
- `After=ethercat.service`：只规定启动顺序，不单独产生依赖，所以与 Requires 配合。
- `Type=simple`：`ExecStart` 进程本身就是主进程，不 fork 到后台。
- `User=root`：当前阶段沿用 root；后续可结合设备组和目录权限降权。
- `StateDirectory=igh-ethercat-diagnostics`：systemd 创建 `/var/lib/igh-ethercat-diagnostics`。
- `WorkingDirectory`：黑匣子的相对 `logs` 路径位于状态目录下。
- `Restart=on-failure`：异常退出自动重启，正常 SIGTERM 停止不反复拉起。

## 输出缓冲

程序连接终端时 stdout 常为行缓冲；连接 journal 管道时可能变成全缓冲，导致日志很久才出现。`enableImmediateFlush(std::cout)` 设置 `unitbuf`，保证每次输出操作及时刷新，便于实时观察故障。代价是系统调用可能增多，1 Hz 诊断频率可以接受。

## 构建和部署测试

```bash
cd course/lesson16
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
cd build && ctest --output-on-failure
```

`systemd_unit` 测试先逐行检查关键设置，再把临时 unit 的 `ExecStart` 替换成 `/bin/true` 做语法验证；`install_layout` 使用临时 `DESTDIR`，避免单元测试真的覆盖系统文件。

曾出现 `missing setting: [Unit]`，说明测试拿到的不是预期 unit 内容或文件未准备完整。之后的 `Unit ethercat.service not found` 则来自 `systemd-analyze verify` 在隔离 unit 路径中找不到真实依赖；测试需要保留系统 unit 搜索路径，而不是删除 `Requires` 来掩盖真实依赖。

## 正式安装

```bash
sudo cmake --install build --prefix /usr/local
sudo systemctl daemon-reload
sudo systemctl enable --now igh-ethercat-diagnostics.service
systemctl status igh-ethercat-diagnostics.service --no-pager
sudo journalctl -u igh-ethercat-diagnostics.service -n 50 --no-pager
```

修改 unit 后必须 `daemon-reload`，让 PID 1 重新读取磁盘配置。修改二进制后通常只需重新安装并 restart。

## 完成标准与验收

- `systemctl is-enabled` 返回 enabled。
- `systemctl is-active` 返回 active。
- Ctrl+C/stop 对应优雅退出，无长时间卡住。
- 制造异常退出时按策略重启。
- 重启整机后服务自动回来，并且 EtherCAT 依赖先就绪。
- 日志连续，黑匣子目录位于 `/var/lib/igh-ethercat-diagnostics`。

下一课将移除生产路径的 shell 子进程，直接通过 ioctl 访问 IgH 内核模块。

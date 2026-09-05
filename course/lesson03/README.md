# Lesson 03：封装 Linux 命令执行

[上一课](../lesson02/README.md) · [课程总目录](../README.md) · [下一课](../lesson04/README.md)

## 本课位置

项目第一次接触真实 IgH 主站。为了快速验证需求，本课通过 `ethercat master -m 0` 获得原始文本；解析和业务逻辑留到后续课程。

## 学习目标

- 理解 `popen()`、`fgets()`、`pclose()` 的职责。
- 学会把声明放在 `.h`、实现放在 `.cpp`。
- 学会用 `CommandResult` 同时返回退出码和输出。
- 理解依赖边界以及 shell 原型的优缺点。

## `popen/fgets/pclose` 是什么

它们是 POSIX C 库接口，不是 C++ 标准库，也不是直接的内核 API。

- `popen(command, "r")`：库函数通常创建管道、派生子进程并通过 shell 执行命令，返回 `FILE*`。
- `fgets(buffer, size, pipe)`：从流中最多读取一行/一段字符，必须检查返回值。
- `pclose(pipe)`：关闭管道并等待子进程，获得等待状态。

真正的内核边界是 `fork/clone`、`execve`、`pipe`、`read`、`wait` 等系统调用。`execCommand()` 是本项目自己封装的普通 C++ 函数，不是内核 API。

## 代码地图和调用链

```text
main.cpp
  -> execCommand("ethercat master -m 0")
       -> popen -> fgets 循环 -> pclose
  <- CommandResult{exit_code, output}
```

- `command_runner.h` 定义公开接口。
- `command_runner.cpp` 隐藏缓冲区、流和等待状态细节。
- `main.cpp` 只负责选择命令并展示结果。
- `test_command_runner.cpp` 验证成功、失败和多行输出等行为。

把 `exit_code` 与 `output` 放在同一结构中，比只返回字符串更可靠：命令可能失败但仍输出重要错误信息，也可能成功且输出为空。

## 编译与运行

```bash
cd course/lesson03
g++ -std=c++17 -Wall -Wextra -Wpedantic -O0 -g \
    main.cpp command_runner.cpp -o command_demo
./command_demo
```

测试：

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -O0 -g \
    test_command_runner.cpp command_runner.cpp -o test_command_runner
./test_command_runner
```

## 风险和设计边界

把动态用户输入直接拼入 shell 命令可能导致命令注入。本阶段命令由程序固定生成，所以风险受控，但仍应把 shell 看作临时基础设施。它还带来子进程开销、PATH 依赖、文本格式依赖和权限差异。Lesson17 会在保持上层接口的情况下替换为 ioctl。

## 调试建议

```bash
gdb ./command_demo
(gdb) break execCommand
(gdb) run
(gdb) next
(gdb) print command
```

进入 libc 后没有源码并不代表项目出错，可用 `finish` 返回自己的函数。

## 练习与完成标准

- 执行一个成功命令和一个不存在的命令，比较退出码与输出。
- 测试多行输出不会被截断。
- 解释为什么每次 `popen()` 都必须配对 `pclose()`。

下一课将把 `ethercat master` 的展示文本转换为 `MasterSnapshot`。

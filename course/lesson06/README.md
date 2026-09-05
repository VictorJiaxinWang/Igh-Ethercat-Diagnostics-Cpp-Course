# Lesson 06：用 CMake 和 CTest 管理工程

[上一课](../lesson05/README.md) · [课程总目录](../README.md) · [下一课](../lesson07/README.md)

## 本课位置

随着源文件和测试增加，手写 `g++ a.cpp b.cpp ...` 容易漏文件、参数不一致。本课不新增 EtherCAT 功能，而是把已有命令执行和解析代码组织成可复用静态库，建立可重复的构建与测试入口。

## 学习目标

- 理解 source tree 与 build tree 分离。
- 理解 library、executable、include directory 和 link dependency。
- 会使用 `cmake -S/-B`、`cmake --build` 和 CTest。
- 理解 `PUBLIC`/`PRIVATE` 的基本传播语义。

## CMake 设计

```text
ethercat_diag_core (STATIC)
  command_runner.cpp
  master_parser.cpp
  slave_parser.cpp
       |
       +--> ethercat_diag_demo
       +--> test_master_parser
       +--> test_slave_parser
```

`target_include_directories(... PUBLIC include)` 表示库自身和链接它的消费者都需要这些头文件路径。`target_compile_features(... PUBLIC cxx_std_17)` 把 C++17 要求传播给消费者。警告选项设为 `PRIVATE`，只控制当前目标的编译。

静态库是目标文件的归档，链接时只取所需对象。它不是运行时服务，也不会自动执行代码。

## 目录结构

```text
lesson06/
├── CMakeLists.txt
├── include/        对外声明
├── src/            实现与 main
└── tests/          测试程序
```

`build/` 是生成物目录，可以重新生成，不应手工编辑其中的 Makefile 或 CTest 文件。

## 构建、运行和测试

```bash
cd course/lesson06
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
./build/ethercat_diag_demo
cd build && ctest --output-on-failure
```

预期有 `master_parser` 和 `slave_parser` 两项测试。

如果在课程根目录运行 `ctest` 并看到 `No tests were found`，原因通常不是测试没编译，而是 CTest 从当前目录寻找 `CTestTestfile.cmake`。进入 `build` 后再运行即可：

```bash
cd build
ctest -N
ctest --output-on-failure
```

`enable_testing()` 启用测试系统，`add_test()` 才把可执行测试注册给 CTest；只有 `add_executable(test_xxx ...)` 还不够。

## 增量构建

修改一个 `.cpp` 后再次执行 `cmake --build build`，CMake 生成的构建系统只重编译受影响文件。修改 `CMakeLists.txt` 后，构建命令通常会自动重新配置；教学中仍建议明确执行一次 `cmake -S . -B build`，便于发现配置错误。

## 完成标准

- 能从空 build 目录完成配置、构建和测试。
- 能解释为什么 demo 和测试都链接 core。
- 能通过 `ctest -R '^master_parser$'` 只运行一项测试。

下一课把两个解析器组合成真正的一次 `NetworkSnapshot` 读取。

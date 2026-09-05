# Lesson22 根因标定设计

## 目标

保持 V2.2 默认诊断行为不变，同时让权重可注入、可验证，并提供批量故障场景验收能力。

## 组件边界

- `RootCauseRuleWeights`：只保存参数和阈值。
- `RootCauseAnalyzer`：保存一份只读参数副本并执行规则。
- `RootCauseCalibration`：批量调用 Analyzer 并比较预期结果。
- `FaultMatrixSummary`：保存各案例结果并计算准确率。
- `root_cause_matrix_demo`：展示四类基线案例的运行方式。

## 兼容性

默认构造 `RootCauseAnalyzer{}` 使用与 Lesson21 相同的权重。现有生产程序、测试和调用代码不需要修改。

## 合法性

整数权重和阈值不得为负；置信度阈值必须在 `[0,1]`。构造失败时抛出 `std::invalid_argument`。

## 验收语义

普通案例要求根因匹配且 `conclusive=true`。预期 UNKNOWN 的案例只要求实际根因为 UNKNOWN。空矩阵准确率定义为 0，避免除零。

## 非目标

- 本课不自动搜索最佳权重；
- 不从 Blackbox 反序列化证据；
- 不把实验权重写入生产配置文件；
- 不开始 Web UI。

自动搜索很容易对少量案例过拟合。先建立足够真实、均衡的故障矩阵，再讨论参数优化方法。

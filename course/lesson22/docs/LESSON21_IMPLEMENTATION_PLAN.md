# Lesson21 实现与验收记录

## 根因模型

- [x] 定义五类 `RootCauseKind`
- [x] 定义候选、报告、置信度和明确性字段
- [x] 保留支持证据、矛盾证据、建议和采集错误

## 分析器

- [x] Master 链路规则
- [x] 故障边界和 Lost Link 规则
- [x] AL Status / AL Status Code 规则
- [x] 端口质量计数增量规则
- [x] 两遍分析，支持跨采样周期关联
- [x] 确定性排序和冲突降级
- [x] 空窗口安全返回 UNKNOWN

## 输出与集成

- [x] 控制台可解释报告
- [x] JSON 序列化和字符串转义
- [x] Blackbox JSONL 追加
- [x] 1 Hz Monitor 运行时接入
- [x] 生产路径保持无 shell

## 测试

- [x] `test_root_cause_analyzer`
- [x] `test_root_cause_formatter`
- [x] 新测试经历预期失败后通过
- [x] 全量 Debug 构建
- [x] 全量 CTest 零失败（39/39）
- [x] 真实 ioctl 探针验证（Master0 / Slave1）

最后三项在课程最终验收时执行并记录结果。

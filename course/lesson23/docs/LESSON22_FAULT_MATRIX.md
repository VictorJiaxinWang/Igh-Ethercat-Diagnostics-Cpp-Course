# V2.2 真实故障矩阵记录表

## 环境信息

```text
日期：
板卡：RK3588
IgH 版本：
Master：
拓扑：
诊断程序版本：Lesson22
```

## 单次实验记录

```text
案例编号：
预期根因：
操作步骤：
重复次数：

实际根因：
第一名分数：
第二名分数：
confidence：
conclusive：
故障边界：

Master Link：
Lost Slaves：
Port Error Deltas：
AL Status：
AL Status Code：
Collection Errors：

是否通过：
备注：
Blackbox 文件：
```

## 建议矩阵

| 编号 | 场景 | 预期 | 次数 | 通过次数 |
| --- | --- | --- | ---: | ---: |
| M1 | Master 至 Slave0 断链 | MASTER_LINK_FAILURE | 5 | |
| B1 | Slave0 至 Slave1 断链 | BOUNDARY_LINK_FAILURE | 5 | |
| B2 | Slave1 至 Slave2 断链 | BOUNDARY_LINK_FAILURE | 5 | |
| S1 | SAFEOP + ERROR | SLAVE_INTERNAL_ERROR | 5 | |
| Q1 | 错误计数增长但不掉站 | LINK_QUALITY_DEGRADATION | 5 | |
| H1 | 正常运行 | UNKNOWN | 5 | |

## 调参纪律

1. 保留原始 Blackbox，不修改实验数据。
2. 每次只改变一组相关权重。
3. 记录修改前后每类场景的结果，而不只看总准确率。
4. 新权重必须通过全部自动测试。
5. 不用同一次实验同时作为调参依据和最终验收依据。

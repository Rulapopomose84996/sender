# AF_XDP Radar Sender Demo Implementation Plan

- 日期：2026-03-23
- 状态：Archived
- 归档原因：本计划对应的单口 AF_XDP demo、真实链路进入证明和单口 `6 Gbps` 基线目标已完成，不再作为当前执行计划。

## 计划目标

本计划原本用于推动以下事项：

- 基于 AF_XDP zero-copy 完成单口 UDP Radar IQ sender demo
- 先形成主机软硬件基线，再进入实现
- 在真实链路上完成单口性能验证
- 将单口目标收敛到 `6 Gbps`

## 实际完成结果

截至归档时，本计划已经收束为以下事实：

- 已形成主机基线文档并完成 `GO` 判定
- 仓库已重整为 demo-only 项目
- sender 主路径、协议切片、IQ 生成、CLI、stats、AF_XDP TX wrapper、最小 attach path、runtime 与验证夹具均已完成
- 已在真实链路上证明 `transport=real`、`mode=zero-copy`
- 修复 `i40e` attach / 发送闭环后，单口两次 `5s` root 实测结果分别为 `5.93008 Gbps` 与 `6.11561 Gbps`
- 两次样本偏差约 `3.13%`，均值约 `6.022845 Gbps`

## 归档结论

这个计划解决的是“单口能否真实进入 AF_XDP 路径，并拿到可比较吞吐基线”的问题。该问题已经收束完成，因此本文件从执行计划转为归档记录。

当前不再从本文件派生新任务。后续工作不再是继续细化单口计划，而是进入新的阶段目标：

- 做三口并行齐发设计
- 目标每个口 `6 Gbps`
- 另一端连接服务器
- 先完成发送段性能测试

## 当前替代入口

- 当前状态与下一步：[`docs/当前状态总览.md`](../../当前状态总览.md)
- 运行方式与现有单口命令：[`docs/runtime.md`](../../runtime.md)
- 主机事实与单口证据：[`docs/baselines/2026-03-23-af-xdp-host-baseline.md`](../../baselines/2026-03-23-af-xdp-host-baseline.md)
- 新阶段计划：[`task_plan.md`](/home/klein/WorkSpace/sender/task_plan.md)

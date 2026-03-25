# 三口单进程三线程发送设计

## 背景

当前仓库已经具备单口 AF_XDP sender 能力，并已拿到单口 `6 Gbps` 量级基线。当前阶段目标切换为：

- 发送端使用 `sender0`、`sender1`、`sender2`
- 三口并发
- 每口目标 `6 Gbps`
- 先完成发送段验证，再讨论接收端联调

当前代码仍是单口运行模型：

- `src/main.cpp` 只有单实例发送循环
- `src/cli.cpp` / `include/demo/cli.h` 只支持单口参数
- `scripts/run_demo.sh` 只支持单口包装

因此，本轮设计要解决的是：在不破坏单口复现路径的前提下，把运行主线升级为单进程三线程多口发送。

## 目标

实现一个单进程、三发送线程的多口发送主线，使 `sender0`、`sender1`、`sender2` 可以在同一进程内独立运行、独立统计、独立限速，并在进程退出时给出每口 summary 和总 summary。

## 非目标

- 本轮不实现接收端应用适配
- 本轮不引入每口多队列调度
- 本轮不做自动降级到双口/单口继续跑
- 本轮不把发送端和接收端的应用层重组/解包逻辑混入首版主线

## 方案选择

已确认采用：

- 单进程
- 三个独立发送线程
- 每口一个完整发送上下文

不采用：

- 单线程轮询三口
- 多进程脚本编排作为主路径
- 共享热路径状态的复杂线程池模型

原因：

- 单线程轮询更容易让三口互相干扰，稳定性和上限都较差
- 多进程编排虽然快，但不符合当前“一步到位、长期统一”的目标
- 共享池/共享状态会显著提高复杂度，不利于先拿到稳定三口主线

## 架构

程序结构调整为：

- 一个主控层
- 三个端口上下文
- 三个发送线程

主控层职责：

- 解析单口模式或多口模式配置
- 创建端口上下文
- 启动、监控、停止线程
- 统一处理信号退出
- 汇总三口最终统计

每个端口上下文独立拥有：

- `ifname`
- `queue_id`
- `cpu`
- `src/dst mac`
- `src/dst ip`
- `src/dst port`
- AF_XDP socket / backend
- rate target
- `StatsCollector`
- 错误状态与最终结果

发送线程职责：

- 绑核
- 打开本口 AF_XDP socket
- 独立执行现有 burst 发送循环
- 独立处理 `submit` / `poll_completions`
- 每 `30s` 打一条心跳日志
- 记录本口 summary

主线程不参与热路径发包，只负责生命周期和汇总。

## 配置设计

保持双模式兼容：

- 现有单口 CLI 保留
- 新增 `--multi-port` 模式

多口模式使用显式前缀参数，而不是隐式列表。例如：

- `--multi-port`
- `--port0-ifname sender0`
- `--port0-queue-id 0`
- `--port0-cpu 0`
- `--port0-src-mac ...`
- `--port0-dst-mac ...`
- `--port0-src-ip ...`
- `--port0-dst-ip ...`
- `--port0-src-port ...`
- `--port0-dst-port ...`
- `--port0-target-gbps 6`

`port1`、`port2` 同理。

共享参数继续保留为全局项：

- `--block-bytes`
- `--blocks-per-burst`
- `--burst-size`
- `--duration-sec`
- `--stats-interval-ms`
- `--pattern`
- `--require-zero-copy`

约束：

- `--multi-port` 模式下强制要求 `stats_interval_ms >= 30000`
- 首版固定要求正好 3 个端口配置完整
- 每口 `target-gbps` 独立指定，不支持“总带宽自动平分”

## 统计与日志

日志分两层：

### 周期性心跳

每口每 `30s` 输出一条心跳，字段收敛为：

- `kind=heartbeat`
- `port`
- `ifname`
- `cpu`
- `avg_gbps`
- `tx_errors`
- `backpressure`
- `status=ok|degraded|failed`

作用：

- 证明线程仍在发包
- 快速判断哪一口掉速或异常
- 避免高频刷屏

### 最终 summary

退出时输出：

- 每口一条 final summary
- 一条总 summary

每口 final summary 至少包含：

- `port`
- `ifname`
- `backend`
- `transport`
- `mode`
- `avg_gbps`
- `wire_bytes`
- `packets`
- `tx_errors`
- `backpressure`
- `backend_submits`
- `backend_polls`
- `status`

总 summary 至少包含：

- `ports=3`
- `aggregate_avg_gbps`
- `aggregate_wire_bytes`
- `aggregate_packets`
- `aggregate_tx_errors`
- `aggregate_backpressure`
- `overall_status`

## 失败语义

首版不允许静默降级。

规则：

- 任一端口初始化失败，整个进程失败退出
- 任一端口运行中出现不可恢复错误，主线程通知其它端口停止，整体失败退出
- 普通回压和瞬时错误只计数，不立即终止

这样做的原因是当前目标是“稳定达到三口各 6 Gbps”，而不是“尽量保持部分口还在发”。

## 文件边界

建议新增/调整的边界如下：

- `include/demo/cli.h`
  - 扩展为支持 `PortRuntimeOptions`、`MultiPortRuntimeOptions`
- `src/cli.cpp`
  - 增加 `--multi-port` 参数解析与校验
- `include/demo/stats.h`
  - 补充多口 summary 所需结构
- `src/stats.cpp`
  - 增加心跳 / summary 计算辅助
- `src/main.cpp`
  - 从单口 `main` 提炼出端口线程执行逻辑与主控逻辑
- `scripts/run_demo.sh`
  - 保持单口路径
- 新增三口脚本，例如 `scripts/run_demo_multi.sh`
  - 负责 `sender0`、`sender1`、`sender2` 的真实运行参数包装
- `tests/cli_test.cpp`
  - 新增多口参数解析测试
- `tests/xdp_tx_test.cpp`
  - 补充多口执行框架相关单测或最小集成测试
- `docs/runtime.md`
  - 增加三口运行方式

## 测试与验收

完成标准：

- 单口模式仍可构建并运行
- 多口模式可以在一个进程中拉起三线程
- 三口每 `30s` 均有独立心跳
- 退出时有每口 final summary 与总 summary
- 三口真实链路测试能够明确给出每口 `avg_gbps`、错误数与回压信息
- 若未达到 `6 Gbps`，也必须能定位到具体口和具体异常类型

建议验证顺序：

1. 编译与现有单测
2. 单口回归
3. 三口短时初始化验证
4. 三口目标时长性能验证

## 当前仍需外部补齐的信息

实现准备阶段仍有一项外部输入尚未冻结：

- 接收端三条链路的口名、IP、MAC、端口规划

这不会阻塞多口执行框架实现，但会阻塞最终真实链路命令模板的冻结。

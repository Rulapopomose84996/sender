# Runtime

这个文件只说明当前可运行能力和下一阶段运行边界，不负责给出阶段结论。当前阶段判断请看 [`docs/当前状态总览.md`](当前状态总览.md)。

## Build

```bash
cmake -S . -B build
cmake --build build
```

构建产物位于 `build/demo_sender`。

## 当前已验证运行方式

当前仓库已经验证的是单口运行路径：

```bash
DEMO_IFNAME=sender0 \
DEMO_XDP_BACKEND=real \
DEMO_DURATION_SEC=5 \
./scripts/run_demo.sh
```

当前单口默认端口口径已经统一为：

- `src_port=9999`
- `dst_port=9999`

如果要开放单口长期发射并手动关闭，可运行：

```bash
sudo env \
  DEMO_IFNAME=sender0 \
  DEMO_XDP_BACKEND=real \
  DEMO_RUN_UNTIL_STOPPED=1 \
  ./scripts/run_demo.sh
```

该模式下：

- 单口持续发送，直到人工 `Ctrl+C` 或发送 `SIGTERM`
- 终端先输出“本次发射状态”
- 运行中默认每 `30s` 输出一次“实时摘要”
- 默认会监听接收端反馈：
  - `0.0.0.0:9999`
- 详细日志完整落盘到项目根目录 `logs/`
- `DEMO_DURATION_SEC` 不再作为截止时间使用

已验证边界：

- 单次真实运行时长限制为 `<= 5s`
- 临时产物统一进入 `tempdata/`
- 提取证据后清理临时目录
- root 条件下可进入 `transport=real`、`mode=zero-copy`

开发或诊断时可以使用：

```bash
DEMO_XDP_BACKEND=auto ./scripts/run_demo.sh
DEMO_XDP_BACKEND=mock ./scripts/run_demo.sh
```

但 `auto` / `mock` 不作为真实性能证据。

## 三口运行入口

当前仓库已经具备三口单进程运行入口：

```bash
DEMO_XDP_BACKEND=mock \
DEMO_DURATION_SEC=30 \
./scripts/run_demo_multi.sh
```

真实链路运行时可切到：

```bash
DEMO_XDP_BACKEND=real \
DEMO_DURATION_SEC=30 \
./scripts/run_demo_multi.sh
```

当前三口脚本默认使用：

- `sender0` / `sender1` / `sender2`
- 每口 `queue-id=0`
- 每口 `target-gbps=6`
- 每口独立 `src/dst mac`
- 每口独立 `src/dst ip`
- 每口默认 `src_port=9999`
- 每口默认 `dst_port=9999`

当前主工作区推荐采用的 sender 默认实现说明见 [`docs/发送端默认实现说明.md`](发送端默认实现说明.md)。

如需覆盖，可用环境变量：

- `DEMO_LOG_DIR`
- `DEMO_FEEDBACK_LISTEN_HOST`
- `DEMO_FEEDBACK_LISTEN_PORT`
- `DEMO_PORT0_IFNAME`、`DEMO_PORT1_IFNAME`、`DEMO_PORT2_IFNAME`
- `DEMO_PORT0_CPU`、`DEMO_PORT1_CPU`、`DEMO_PORT2_CPU`
- `DEMO_PORT0_TARGET_GBPS`、`DEMO_PORT1_TARGET_GBPS`、`DEMO_PORT2_TARGET_GBPS`
- `DEMO_PORT0_SRC_IP` / `DST_IP` / `SRC_MAC` / `DST_MAC` / `SRC_PORT` / `DST_PORT`
- 其余两个口同理

## 三口运行边界

下一阶段目标是三口并行齐发、每口 `6 Gbps`，且另一端连接服务器。当前边界明确为：

- 三口主线已固定为单进程三线程
- 周期性运行日志采用 `30s` 心跳
- 终端默认只显示“本次发射状态 + 实时摘要 / 结束摘要 / 结束汇总”
- 详细调试日志默认写入项目根目录 `logs/`
- sender 当前已接收并聚合 receiver 单向 UDP JSON 反馈
- 退出时输出每口 final summary 与总 aggregate summary
- 首轮多口测试先看发送段性能，不先承诺接收端应用处理结论
- 接收端联调和接收端应用适配不属于当前完成定义

## 当前本机三口候选口

截至 `2026-03-25`，本机已确认的三口候选发送接口为：

- `sender0` -> `172.20.11.11/24`
- `sender1` -> `172.20.12.12/24`
- `sender2` -> `172.20.13.13/24`

备用口：

- `sender3` -> `172.20.14.14/24`，当前 `NO-CARRIER`

更完整的本机设置证据见 [`docs/baselines/2026-03-25-three-port-link-baseline.md`](baselines/2026-03-25-three-port-link-baseline.md)。

因此，当前还需继续补齐的是：

- 与服务器对接的最终真实链路参数冻结
- 三口真实链路压测证据
- 若三口 `6 Gbps` 不稳定时的瓶颈定位与下一轮优化策略

## 预检查

如需先确认接口 attach 决策，可运行：

```bash
./scripts/setup_af_xdp.sh --ifname sender0 --decision-only
```

多口阶段开始后，应对每个目标口分别执行同类预检查。

## 说明

- `DEMO_DURATION_SEC` 当前仍按 `<= 5` 秒约束理解
- `DEMO_XDP_BACKEND` 支持 `auto`、`real`、`mock`
- 默认端口口径当前统一为 `9999 -> 9999`
- `DEMO_LOG_DIR` 可覆盖默认日志落盘目录；默认是项目根目录 `logs/`
- `DEMO_FEEDBACK_LISTEN_HOST` / `DEMO_FEEDBACK_LISTEN_PORT` 可覆盖 sender 本地反馈监听地址；默认 `0.0.0.0:9999`
- 三口模式下 `stats_interval_ms` 最小为 `30000`
- 单口阶段证据与事实请看 [`docs/baselines/环境硬件工具基线.md`](baselines/环境硬件工具基线.md)

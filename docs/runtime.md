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
DEMO_IFNAME=enp1s0f2np2 \
DEMO_XDP_BACKEND=real \
DEMO_DURATION_SEC=5 \
./scripts/run_demo.sh
```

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

## 下一阶段运行边界

下一阶段目标是三口并行齐发、每口 `6 Gbps`，且另一端连接服务器。这里先明确边界：

- 当前 runtime 文档只沉淀了单口已验证命令
- 三口并发命令模板、端口映射、CPU 绑核和统计拆分还未冻结
- 首轮多口测试先看发送段性能，不先承诺接收端应用处理结论

因此，下一阶段会先补齐：

- 三口并发运行模型
- 每口独立统计字段
- 与服务器对接的真实链路命令模板
- 多口测试时的日志和证据提取规则

## 预检查

如需先确认接口 attach 决策，可运行：

```bash
./scripts/setup_af_xdp.sh --ifname enp1s0f2np2 --decision-only
```

多口阶段开始后，应对每个目标口分别执行同类预检查。

## 说明

- `DEMO_DURATION_SEC` 当前仍按 `<= 5` 秒约束理解
- `DEMO_XDP_BACKEND` 支持 `auto`、`real`、`mock`
- 单口阶段证据与事实请看 [`docs/baselines/2026-03-23-af-xdp-host-baseline.md`](baselines/2026-03-23-af-xdp-host-baseline.md)

# Runtime

这个文件只说明如何构建、如何运行，以及真实链路实测时的临时文件规则。当前真实链路结论请看 [`docs/当前状态总览.md`](当前状态总览.md)，事实证据请看 [`docs/baselines/2026-03-23-af-xdp-host-baseline.md`](baselines/2026-03-23-af-xdp-host-baseline.md)。

## Build

用标准 CMake 流程构建：

```bash
cmake -S . -B build
cmake --build build
```

构建产物会生成在 `build/demo_sender`。

## Preflight

先用 AF_XDP 辅助脚本检查目标接口和 attach 决策：

```bash
./scripts/setup_af_xdp.sh --ifname lo --decision-only
```

在真实硬件验证时，把 `--ifname` 换成实际网口名。

## Demo Run

统一通过 `scripts/run_demo.sh` 启动：

```bash
./scripts/run_demo.sh
```

脚本会使用单次 sender 调用、样例 MAC/IP/port、每次 burst 一个 block，并把临时测量输出放到 `tempdata/`，提取最终摘要后再删除临时文件。

运行时会先打印 `backend=`、`preference=`、`transport=`，再打印 `mode=`、`blocks=`、`bursts=`、`packets=`、`wire_bytes=`、`avg_gbps=`、`tx_errors=`、`backpressure=`、`backend_submits=` 和 `backend_polls=`。

真实链路尝试时，使用：

```bash
DEMO_IFNAME=enp1s0f2np2 \
DEMO_XDP_BACKEND=real \
DEMO_DURATION_SEC=5 \
./scripts/run_demo.sh
```

开发和诊断时可以用 `DEMO_XDP_BACKEND=auto` 或 `mock`，但这不作为真实硬件吞吐证据。

当前实测说明：

- 在 `i40e` 接口上，显式 attach 最小 XDP 程序后，真实路径已经可以进入 `transport=real` / `mode=zero-copy`。
- 当前已经拿到两次 `<= 5s` 的可比较结果，吞吐分别约为 `5.93 Gbps` 和 `6.12 Gbps`。
- 更完整的中文状态解释与结论边界，请看 [`docs/当前状态总览.md`](当前状态总览.md)。

## Notes

- `--help` 会打印运行参数摘要。
- `--duration-sec` 会限制循环时长。
- `--burst-size` 会限制每次 TX burst 发送的 fragment 数。
- `--blocks-per-burst` 会限制单次 burst 可推进的 block 数。
- `--target-gbps` 和 `--target-pps` 是可选的 pacing hint。
- `DEMO_DURATION_SEC` 会被 `scripts/run_demo.sh` 限制到 `<= 5` 秒，符合后续实测约束。
- `DEMO_XDP_BACKEND` 支持 `auto`、`real`、`mock`。

## 当前边界

- 本文件不判断当前是否已经形成稳定可比较吞吐基线，这个结论由 [`docs/当前状态总览.md`](当前状态总览.md) 统一维护。
- 临时测量目录只应该出现在 `tempdata/` 下。
- 提取证据后，应删除对应的临时输出目录。
- 本文件不重复写 `6 Gbps` 差距结论，统一以 [`docs/当前状态总览.md`](当前状态总览.md) 为准。

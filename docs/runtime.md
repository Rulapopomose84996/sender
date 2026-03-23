# Runtime

The current sender runtime is a bounded demo loop built on the CLI, protocol, IQ generation, packet builder, pacing/stats, and XDP wrapper abstractions. The runtime now has a real AF_XDP-capable backend path, but it still keeps a safe mock fallback for development runs when hardware or queue setup is not ready.

## Build

Configure and build the project with CMake:

```bash
cmake -S . -B build
cmake --build build
```

This produces `build/demo_sender`.

## Verification

The full verified command list and recorded outputs are kept in [`docs/baselines/2026-03-23-af-xdp-host-baseline.md`](docs/baselines/2026-03-23-af-xdp-host-baseline.md). This file keeps only the runtime-specific usage notes and current status.

## Preflight

Run the AF_XDP helper to inspect the target interface and decide whether an attach path is needed:

```bash
./scripts/setup_af_xdp.sh --ifname lo --decision-only
```

Use a real interface name when you are evaluating actual hardware.

## Demo Run

The canonical demo entry point is `scripts/run_demo.sh`:

```bash
./scripts/run_demo.sh
```

The script uses a single sender invocation with sample MAC/IP/port values, one block per burst, and a 10 Gbps target pacing hint. It writes temporary measurement output under `tempdata/`, extracts the final summary, and then deletes the temporary files.

The runtime startup line reports `backend=`, `preference=`, and `transport=`. The summary line reports `mode=`, `blocks=`, `bursts=`, `packets=`, `wire_bytes=`, `avg_gbps=`, `tx_errors=`, `backpressure=`, `backend_submits=`, and `backend_polls=`.

For real-hardware attempts, set `DEMO_XDP_BACKEND=real` and point `DEMO_IFNAME` at the validated interface. For development safety, `DEMO_XDP_BACKEND=auto` keeps the mock fallback enabled when the real AF_XDP open path cannot be proven.

## Notes

- `--help` prints the runtime option summary.
- `--duration-sec` bounds the loop.
- `--burst-size` caps the number of fragments submitted per TX burst.
- `--blocks-per-burst` caps how many blocks can advance in one burst cycle.
- `--target-gbps` and `--target-pps` are optional pacing hints.
- `DEMO_DURATION_SEC` is clamped to `<= 5` seconds by `scripts/run_demo.sh` for measurement runs.
- `DEMO_XDP_BACKEND` controls backend selection: `auto`, `real`, or `mock`.

## Current Limitations

- Real AF_XDP transmit evidence still depends on a validated interface and a successful open/submit path; the runtime reports `transport=real` only when that path is actually exercised.
- The current `6 Gbps` target is a later optimization goal, not a verified hardware result.
- The loopback preflight path can skip attach, and the demo warns when running without root privileges.
- 临时测量文件放在 `tempdata/` 下，提取证据后会自动清理。

中文摘要：当前 runtime 先给出 `backend=` / `preference=` / `transport=` 的运行状态，再给出汇总字段；现有证据仍不足以证明真实 AF_XDP 硬件收发。

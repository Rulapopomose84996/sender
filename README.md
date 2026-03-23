# AF_XDP Radar Sender Demo

This repository contains a bounded AF_XDP radar IQ sender demo and the host baseline needed to decide whether AF_XDP zero-copy is viable on the current machine. The implementation is still in a functional stage: the sender runs through a mockable XDP backend, and the current throughput evidence is a functional baseline rather than a real AF_XDP transmit result.

## Workflow

The baseline-first workflow is mandatory:

1. Collect and review the host baseline in `docs/baselines/2026-03-23-af-xdp-host-baseline.md`.
2. Use the approved design in `docs/superpowers/specs/2026-03-23-af-xdp-radar-demo-design.md` and the implementation plan in `docs/superpowers/plans/2026-03-23-af-xdp-radar-demo.md`.
3. Only then proceed with the sender implementation and runtime verification.

## Build Requirements

Verified build inputs on this host:

- Linux x86_64 with AF_XDP and BPF support enabled in the kernel.
- `cmake 3.28.3`
- `gcc/g++ 13.3.0`
- `clang/clang++ 18.1.3`
- `ninja 1.11.1`
- `pkg-config 1.8.1`
- `libbpf 1.3.0`
- `/usr/include/linux/if_xdp.h`, `/usr/include/bpf/bpf.h`, and `/usr/include/bpf/libbpf.h`

- The demo targets Linux on the current host baseline and assumes an MTU 1500 Ethernet path.
- The repository keeps the approved design docs and baseline facts as the source of truth for scope and environment fit.

## Build

Use the standard CMake flow:

```bash
cmake -S . -B build
cmake --build build
```

Verified commands and recorded outputs are kept in [`docs/baselines/2026-03-23-af-xdp-host-baseline.md`](docs/baselines/2026-03-23-af-xdp-host-baseline.md).

## Run

Runtime entry points are available through `scripts/run_demo.sh`:

```bash
./scripts/run_demo.sh
```

Current limitations:

- The runtime prints a startup line with `backend=`, `preference=`, and `transport=`, then a summary line with `mode=`, `blocks=`, `bursts=`, `packets=`, `wire_bytes=`, `avg_gbps=`, `tx_errors=`, `backpressure=`, `backend_submits=`, and `backend_polls=`.
- The current single-port throughput evidence is documented in the baseline as a mock-backend functional-stage result, not a measured AF_XDP hardware result.
- `6 Gbps` is the later optimization target on the real transmit path and has not yet been validated on hardware.

中文摘要：当前 runtime 仍以 mock 后端证据为主，`backend=` / `preference=` / `transport=` 只是运行状态描述，不代表真实 AF_XDP 硬件收发已经被证明。

See [`docs/runtime.md`](docs/runtime.md) and [`docs/baselines/2026-03-23-af-xdp-host-baseline.md`](docs/baselines/2026-03-23-af-xdp-host-baseline.md) for the verification record.

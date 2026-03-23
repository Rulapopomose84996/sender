# AF_XDP Radar Sender Demo

This repository is currently a placeholder for a demo-only AF_XDP radar IQ sender. The goal is to keep the codebase focused on a single transmit path, a minimal custom packet format, and the host baseline needed to decide whether AF_XDP zero-copy is viable on the current machine.

## Workflow

The baseline-first workflow is mandatory:

1. Collect and review the host baseline in `docs/baselines/2026-03-23-af-xdp-host-baseline.md`.
2. Use the approved design in `docs/superpowers/specs/2026-03-23-af-xdp-radar-demo-design.md` and the implementation plan in `docs/superpowers/plans/2026-03-23-af-xdp-radar-demo.md`.
3. Only then proceed with the sender implementation and runtime verification.

## Requirements

- AF_XDP is the required transmit path for the demo.
- The demo targets Linux on the current host baseline and assumes an MTU 1500 Ethernet path.
- The repository keeps the approved design docs and baseline facts as the source of truth for scope and environment fit.

## Build

The implementation is not present yet, so the build entry points only establish the planned CMake-based layout:

```bash
cmake -S . -B build
cmake --build build
```

## Run

Runtime entry points will be added with the demo implementation. There is no `demo_sender` executable yet, but the intended high-level commands are:

```bash
./build/demo_sender --help
./scripts/collect_platform_baseline.sh
```

# Runtime

The current sender runtime is a bounded demo loop built on the CLI, protocol, IQ generation, packet builder, pacing/stats, and XDP wrapper abstractions. It is intentionally mockable at this stage: the binary exercises the sender pipeline, but the backend path is still a stand-in rather than a real AF_XDP transmit socket.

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

The script uses a single sender invocation with sample MAC/IP/port values, one block per burst, and a 10 Gbps target pacing hint. The current runtime emits summary stats and uses the mockable XDP backend path, so it is safe to run on a development machine without an attached AF_XDP-capable NIC.

Runtime evidence from the bounded invocation is recorded in the baseline document. At this stage the runtime is confirmed functional on the mock backend only; it is not yet a real AF_XDP transmit measurement.

## Notes

- `--help` prints the runtime option summary.
- `--duration-sec` bounds the loop.
- `--burst-size` caps the number of fragments submitted per TX burst.
- `--blocks-per-burst` caps how many blocks can advance in one burst cycle.
- `--target-gbps` and `--target-pps` are optional pacing hints.

## Current Limitations

- Real AF_XDP transmit evidence is still missing.
- The current `6 Gbps` target is a later optimization goal, not a verified hardware result.
- The loopback preflight path can skip attach, and the demo warns when running without root privileges.

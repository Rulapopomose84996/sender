# Runtime

The current sender runtime is a bounded demo loop built on the CLI, protocol, IQ generation, packet builder, pacing/stats, and XDP wrapper abstractions. It is intentionally mockable at this stage: the binary exercises the sender pipeline, but the backend path is still a stand-in rather than a real AF_XDP transmit socket.

## Build

Configure and build the project with CMake:

```bash
cmake -S . -B build
cmake --build build
```

This produces `build/demo_sender`.

## Verified Commands

These commands were run successfully on the current host:

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
bash -n scripts/collect_platform_baseline.sh
bash -n scripts/setup_af_xdp.sh
bash -n scripts/run_demo.sh
./scripts/run_demo.sh
```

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

Runtime evidence from the bounded invocation:

- The sender printed `using mockable XDP backend; no real packet transmission yet`.
- The summary reported `blocks=230791`, `packets=692373`, `wire_bytes=1013172490`, `tx_errors=0`, `backend_submits=692373`, and `backend_polls=230791`.
- The measured functional-stage throughput was `avg_gbps=8.10537` during the run and `avg_gbps=8.10498` at shutdown.
- This is a mock-backend baseline only. It is not a real AF_XDP transmit measurement.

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

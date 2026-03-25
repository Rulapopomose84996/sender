# Three-Port Single-Process Sender Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a single-process, three-thread AF_XDP sender path that can run `sender0`, `sender1`, and `sender2` concurrently with per-port isolation, 30-second heartbeats, and aggregated final summaries while preserving the existing single-port path.

**Architecture:** Extend the CLI into dual single-port / multi-port modes, introduce explicit per-port runtime option structures, lift the current single-port send loop into a reusable per-port worker routine, and add a lightweight process-level coordinator that owns thread lifecycle, failure propagation, and aggregate reporting. Keep hot-path state isolated per port and keep the existing shell wrapper for single-port execution unchanged.

**Tech Stack:** C++20, CMake, AF_XDP/libbpf, existing demo sender modules, Bash runtime wrappers, repository unit tests.

---

## File Map

- Modify: `include/demo/cli.h`
  - Define multi-port option structures and parsing entry points.
- Modify: `src/cli.cpp`
  - Parse `--multi-port` and prefixed `--portN-*` arguments.
- Modify: `include/demo/stats.h`
  - Add per-port status/summary structs and aggregate summary helpers.
- Modify: `src/stats.cpp`
  - Implement helper logic for heartbeats and aggregate reporting.
- Modify: `src/main.cpp`
  - Extract port worker loop, add coordinator, retain single-port mode.
- Modify: `tests/cli_test.cpp`
  - Add multi-port argument parsing coverage.
- Modify: `tests/xdp_tx_test.cpp`
  - Add focused behavior checks for multi-port execution plumbing where feasible.
- Create: `scripts/run_demo_multi.sh`
  - Provide a concrete three-port runtime entry for sender-side testing.
- Modify: `docs/runtime.md`
  - Add the new three-port command path and boundaries.
- Modify: `task_plan.md`
  - Track implementation phases and verification.
- Modify: `findings.md`
  - Record implementation decisions and runtime constraints.
- Modify: `progress.md`
  - Record work completed and verification evidence.

### Task 1: Lock CLI Shape And Failing Tests

**Files:**
- Modify: `include/demo/cli.h`
- Modify: `src/cli.cpp`
- Test: `tests/cli_test.cpp`

- [ ] **Step 1: Inspect current CLI tests and locate the single-port assumptions**

Run:

```bash
sed -n '1,260p' tests/cli_test.cpp
```

Expected: existing tests validate single-port parsing only.

- [ ] **Step 2: Write a failing test for valid three-port parsing**

Add a test in `tests/cli_test.cpp` that passes:

```text
--multi-port
--port0-ifname sender0 --port0-queue-id 0 --port0-cpu 0 --port0-target-gbps 6
--port1-ifname sender1 --port1-queue-id 0 --port1-cpu 1 --port1-target-gbps 6
--port2-ifname sender2 --port2-queue-id 0 --port2-cpu 2 --port2-target-gbps 6
```

plus all required MAC/IP/port fields and shared fields, then asserts:

- multi-port mode is selected
- all three port records are present
- shared options are preserved

- [ ] **Step 3: Write a failing test for invalid multi-port heartbeat interval**

Add a test asserting `--multi-port --stats-interval-ms 1000` throws with an error indicating the interval must be at least `30000`.

- [ ] **Step 4: Run CLI tests to verify failure**

Run:

```bash
cmake --build build --target cli_test
ctest --test-dir build --output-on-failure -R cli_test
```

Expected: new tests fail because multi-port parsing does not exist yet.

- [ ] **Step 5: Implement minimal multi-port option structures**

Update `include/demo/cli.h` to add:

- `PortRuntimeOptions`
- `CommonRuntimeOptions` or equivalent shared option carrier
- `MultiPortRuntimeOptions`
- a top-level parsed mode container such as `ParsedRuntime`

Keep single-port structures available so current callers can keep compiling during the transition.

- [ ] **Step 6: Implement parser support in `src/cli.cpp`**

Add prefixed parsing and validation for:

- `--multi-port`
- `--port0-*`
- `--port1-*`
- `--port2-*`

Validate:

- exactly three ports are present in multi-port mode
- all per-port required fields are present
- `stats_interval_ms >= 30000` in multi-port mode
- `target-gbps` is positive per port

- [ ] **Step 7: Re-run CLI tests**

Run:

```bash
ctest --test-dir build --output-on-failure -R cli_test
```

Expected: CLI tests pass.

### Task 2: Add Port-Level Summary Types And Tests

**Files:**
- Modify: `include/demo/stats.h`
- Modify: `src/stats.cpp`
- Test: `tests/xdp_tx_test.cpp`

- [ ] **Step 1: Inspect current stats implementation**

Run:

```bash
sed -n '1,260p' src/stats.cpp
```

Expected: only single-port burst accounting and collector helpers exist.

- [ ] **Step 2: Write a failing test for aggregate summary helpers**

Add a focused test that builds three synthetic per-port summary objects and asserts aggregate bytes, packets, error counters, and average Gbps are combined correctly.

- [ ] **Step 3: Run the targeted test to verify failure**

Run:

```bash
cmake --build build --target xdp_tx_test
ctest --test-dir build --output-on-failure -R xdp_tx_test
```

Expected: the new summary helper test fails because the helper types/functions do not exist.

- [ ] **Step 4: Add summary/status structures**

Implement in `include/demo/stats.h` / `src/stats.cpp`:

- `PortExecutionStatus`
- `PortHeartbeatSnapshot`
- `PortFinalSummary`
- `AggregateFinalSummary`

- [ ] **Step 5: Implement aggregate helper logic**

Add helper functions that combine per-port final summaries into a process-level summary without touching send-loop behavior yet.

- [ ] **Step 6: Re-run targeted tests**

Run:

```bash
ctest --test-dir build --output-on-failure -R xdp_tx_test
```

Expected: targeted tests pass.

### Task 3: Refactor `main.cpp` Into Reusable Single-Port Worker Logic

**Files:**
- Modify: `src/main.cpp`
- Test: `tests/xdp_tx_test.cpp`

- [ ] **Step 1: Extract the existing single-port send loop into a reusable worker function**

Create an internal worker routine that accepts a single-port runtime record and returns a final summary/result object.

- [ ] **Step 2: Preserve current single-port behavior through the worker**

Update `main()` so the existing single-port path is routed through the new worker with no functional changes beyond refactoring.

- [ ] **Step 3: Build the project and run existing tests**

Run:

```bash
cmake --build build
ctest --test-dir build --output-on-failure
```

Expected: build succeeds and existing tests remain green.

- [ ] **Step 4: Run single-port mock regression**

Run:

```bash
DEMO_XDP_BACKEND=mock ./scripts/run_demo.sh
```

Expected: a single summary line is printed and the command exits successfully.

### Task 4: Add Multi-Port Coordinator And Thread Lifecycle

**Files:**
- Modify: `src/main.cpp`
- Test: `tests/xdp_tx_test.cpp`

- [ ] **Step 1: Write a failing focused test for multi-port lifecycle if practical**

If the test harness can cover it, add a focused test that exercises a coordinator over mock backends and asserts:

- three workers are launched
- final aggregate summary is produced
- an unrecoverable worker failure propagates to process failure

If the existing test harness cannot cover this cleanly, document the gap in `findings.md` and proceed with implementation plus runtime verification.

- [ ] **Step 2: Implement a coordinator structure in `src/main.cpp`**

Add a process-level controller that:

- owns a stop flag
- launches three threads
- joins threads
- collects per-port results
- computes aggregate summary

- [ ] **Step 3: Implement unrecoverable failure propagation**

If any worker fails to initialize or returns an unrecoverable runtime error:

- set stop flag
- request orderly shutdown of other workers
- return non-zero exit from `main()`

- [ ] **Step 4: Implement `30s` heartbeats**

Each worker emits one heartbeat every `30000 ms` containing:

- `port`
- `ifname`
- `cpu`
- `avg_gbps`
- `tx_errors`
- `backpressure`
- `status`

- [ ] **Step 5: Emit final per-port and aggregate summaries**

Ensure output includes:

- one final summary per port
- one aggregate process summary

- [ ] **Step 6: Build and run the full test suite**

Run:

```bash
cmake --build build
ctest --test-dir build --output-on-failure
```

Expected: build and tests pass.

### Task 5: Add Three-Port Runtime Wrapper And Docs

**Files:**
- Create: `scripts/run_demo_multi.sh`
- Modify: `docs/runtime.md`
- Modify: `README.md` only if navigation wording must change

- [ ] **Step 1: Inspect current wrapper conventions**

Run:

```bash
sed -n '1,260p' scripts/run_demo.sh
```

Expected: the existing wrapper handles build, attach, cleanup, and single summary extraction.

- [ ] **Step 2: Create `scripts/run_demo_multi.sh`**

Implement a Bash wrapper that:

- preserves `tempdata/` behavior
- performs per-interface attach/setup checks
- calls the binary in `--multi-port` mode for `sender0`, `sender1`, `sender2`
- leaves single-port wrapper untouched

- [ ] **Step 3: Update runtime documentation**

Add:

- a multi-port command template
- the `30s` heartbeat expectation
- the requirement that single-port remains valid
- a note that receiving-side adaptation is still outside this phase’s completion criteria

- [ ] **Step 4: Shell-validate the wrapper**

Run:

```bash
bash -n scripts/run_demo.sh
bash -n scripts/run_demo_multi.sh
```

Expected: both scripts parse cleanly.

### Task 6: Perform Sender-Side Verification

**Files:**
- Modify: `progress.md`
- Modify: `findings.md`
- Modify: `task_plan.md`

- [ ] **Step 1: Run single-port real-path regression if permitted in the current environment**

Run:

```bash
DEMO_IFNAME=sender0 DEMO_XDP_BACKEND=real DEMO_DURATION_SEC=5 ./scripts/run_demo.sh
```

Expected: single-port summary appears and confirms the refactor did not break the existing path.

- [ ] **Step 2: Run a short three-port real-path smoke test**

Run the new wrapper with a short duration sufficient to confirm:

- all three ports initialize
- heartbeats appear at the expected interval if duration is long enough
- final summaries are emitted

- [ ] **Step 3: Run the target-duration three-port test**

Run the real-path three-port command for the agreed validation duration and capture:

- per-port `avg_gbps`
- `tx_errors`
- `backpressure`
- aggregate throughput

- [ ] **Step 4: Update planning files with actual evidence**

Record:

- exact commands run
- whether heartbeats appeared
- whether each port reached `6 Gbps`
- any bottleneck signatures

- [ ] **Step 5: Update current docs if runtime wording changed during verification**

Touch only the minimal active docs required to keep current-state wording accurate.

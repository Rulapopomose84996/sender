# AF_XDP Radar Sender Demo Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build a clean single-purpose AF_XDP-based UDP radar IQ sender demo, but only after producing a host-specific platform baseline that proves what this machine has, what it lacks, and whether AF_XDP zero-copy is viable.

**Architecture:** The work starts with a fact-only baseline document for the current development/test host, including toolchain, kernel, NIC, driver, firmware, interface, and peer-link state. Only after the baseline is written and reviewed do we clean the repository into a focused C++/CMake project, implement the custom fragmentation protocol and AF_XDP TX path, then verify both correctness and host fit with unit tests plus AF_XDP runtime checks.

**Tech Stack:** C++20, CMake, GoogleTest, libbpf/AF_XDP, Linux networking tools (`ip`, `ethtool`, `lspci`, `bpftool` when present), shell scripts for environment checks.

---

## Planned File Structure

### Documents

- Create: `docs/baselines/2026-03-23-af-xdp-host-baseline.md`
- Create: `docs/runtime.md`
- Keep/Reference: `docs/superpowers/specs/2026-03-23-af-xdp-radar-demo-design.md`

### Build and Config

- Create: `CMakeLists.txt`
- Create: `cmake/CompilerWarnings.cmake`
- Create: `cmake/Dependencies.cmake`
- Create: `.gitignore`

### Source

- Create: `include/demo/cli.h`
- Create: `include/demo/protocol.h`
- Create: `include/demo/iq_generator.h`
- Create: `include/demo/packet_builder.h`
- Create: `include/demo/stats.h`
- Create: `include/demo/xdp_tx.h`
- Create: `src/main.cpp`
- Create: `src/cli.cpp`
- Create: `src/protocol.cpp`
- Create: `src/iq_generator.cpp`
- Create: `src/packet_builder.cpp`
- Create: `src/stats.cpp`
- Create: `src/xdp_tx.cpp`
- Create: `src/xdp_prog.c`

### Scripts

- Create: `scripts/collect_platform_baseline.sh`
- Create: `scripts/setup_af_xdp.sh`
- Create: `scripts/run_demo.sh`

### Tests

- Create: `tests/protocol_test.cpp`
- Create: `tests/packet_builder_test.cpp`
- Create: `tests/iq_generator_test.cpp`
- Create: `tests/cli_test.cpp`
- Create: `tests/xdp_tx_test.cpp`
- Create: `tests/reassembly_fixture.h`
- Create: `tests/reassembly_fixture.cpp`

## Task 1: Produce Host Platform Baseline

**Files:**
- Create: `docs/baselines/2026-03-23-af-xdp-host-baseline.md`
- Create: `scripts/collect_platform_baseline.sh`
- Modify: `docs/superpowers/specs/2026-03-23-af-xdp-radar-demo-design.md` only if baseline facts force a design correction

- [ ] **Step 1: Write the failing baseline collector contract**

Create `scripts/collect_platform_baseline.sh` with comments and TODO sections for:

```bash
#!/usr/bin/env bash
set -euo pipefail

# TODO: collect OS, kernel, CPU, memory, toolchain, libbpf, BPF headers,
# NIC, driver, firmware, interfaces, MTU, VLAN, kernel XDP config, peer-link facts.
# TODO: emit markdown-ready sections or raw facts for the baseline doc.
exit 1
```

- [ ] **Step 2: Run the collector to verify it fails**

Run: `bash scripts/collect_platform_baseline.sh`
Expected: non-zero exit because the collector is not implemented yet

- [ ] **Step 3: Implement the baseline collector**

Implement fact gathering with commands such as:

```bash
uname -a
cat /etc/os-release
lscpu
free -h
df -h
whoami
id
gcc --version
clang --version
cmake --version
pkg-config --modversion libbpf
bpftool version
ip -details link show
ip addr show
ip route show
ethtool -i <ifname>
ethtool -k <ifname>
ethtool -l <ifname>
ethtool <ifname>
lspci -nnk
```

Record missing commands explicitly instead of hiding failures.

The collector must also probe:

```bash
g++ --version
clang++ --version
make --version
ninja --version
llvm-config --version
llc --version
pkg-config --cflags libbpf
test -f /usr/include/linux/if_xdp.h
test -f /usr/include/bpf/bpf.h
test -f /usr/include/bpf/libbpf.h
grep -E 'CONFIG_XDP_SOCKETS(=y|=m)' /boot/config-$(uname -r)
zgrep -E 'CONFIG_XDP_SOCKETS(=y|=m)' /proc/config.gz
```

- [ ] **Step 4: Run the collector and capture facts**

Run: `bash scripts/collect_platform_baseline.sh`
Expected: successful structured output with all available host and NIC facts

- [ ] **Step 4A: Probe peer-port or loopback-link status explicitly**

The collector must record one concrete outcome for the transmit test path:

- direct peer interface is present and link-up
- same-host loopback cable or back-to-back port pair is present
- peer path is unknown / unavailable

Use host facts such as:

```bash
ip -details link show
ethtool <ifname>
bridge link
```

and document which interface or port pair is intended for the sender path.

- [ ] **Step 5: Write the baseline markdown document**

Populate `docs/baselines/2026-03-23-af-xdp-host-baseline.md` with:

- facts only
- AF_XDP fit conclusion
- missing items
- blockers
- risks
- peer-port or loopback-link status

- [ ] **Step 6: Review the baseline for decision quality**

Check that the baseline answers:

- what this machine has
- what it lacks
- whether AF_XDP zero-copy is plausible
- what blocks implementation today
- whether `CONFIG_XDP_SOCKETS` is available
- what the intended peer-port or loopback path is, and whether it is actually link-up

- [ ] **Step 7: Enforce the go/no-go decision gate**

Classify the host into exactly one of:

- `GO`: AF_XDP zero-copy path is viable on this host
- `HOLD`: missing but recoverable prerequisites must be fixed before implementation
- `STOP`: host constraints invalidate the approved AF_XDP path and require a design decision

If the outcome is `HOLD` or `STOP`, do not continue to repo cleanup or feature implementation until the issue is resolved and the baseline doc is updated.

- [ ] **Step 8: Commit**

```bash
git add scripts/collect_platform_baseline.sh docs/baselines/2026-03-23-af-xdp-host-baseline.md
git commit -m "docs: add host AF_XDP platform baseline"
```

## Task 2: Clean the Repository Into a Demo-Only Project

**Files:**
- Modify/Delete/Create: repository root files to match the planned structure
- Keep: `docs/superpowers/specs/2026-03-23-af-xdp-radar-demo-design.md`
- Keep: `docs/baselines/2026-03-23-af-xdp-host-baseline.md`
- Create: `README.md`
- Create: `.gitignore`

**Precondition:** Task 1 baseline outcome must be `GO`.

- [ ] **Step 1: Write a cleanup manifest**

Create a short note in the commit message draft or working notes listing:

- files to preserve
- files to replace
- files to remove from the old scaffold

- [ ] **Step 2: Verify the current tree before cleanup**

Run: `rg --files`
Expected: confirm the current minimal scaffold and docs before deleting anything

- [ ] **Step 3: Remove non-demo project content**

Delete or replace obsolete scaffolding that does not belong to the demo-only repository, while preserving user-owned untracked planning files.

- [ ] **Step 4: Add the new project-level README and .gitignore**

`README.md` should state:

- project purpose
- baseline-first workflow
- AF_XDP requirement
- build/run entry points

- [ ] **Step 5: Verify the repo shape**

Run: `find . -maxdepth 3 -type f | sort`
Expected: only demo-relevant files remain

- [ ] **Step 6: Commit**

```bash
git add README.md .gitignore .
git commit -m "chore: reshape repository for AF_XDP demo"
```

## Task 2A: Reset History to a Demo-Only Root

**Files:**
- Modify: git history for the local branch after the cleanup and baseline artifacts are in place

**Precondition:** Task 1 baseline outcome must be `GO`.

- [ ] **Step 1: Verify the user-approved history strategy**

Confirm that the repository should be rebuilt as a demo-only history with a new root commit, matching the approved spec.

- [ ] **Step 2: Snapshot the current rewritten content set**

Run: `git status --short`
Expected: only the intended demo-era files are staged or ready to stage

- [ ] **Step 3: Create the clean root history**

Use a non-interactive history reset strategy such as an orphan branch or equivalent scripted flow so the resulting branch starts from the demo-only tree.

- [ ] **Step 4: Verify the new history shape**

Run: `git log --oneline --decorate -n 5`
Expected: the branch starts from the new demo root and no old project commits remain in the active branch history

- [ ] **Step 5: Commit or finalize the root state**

```bash
git add .
git commit -m "chore: initialize AF_XDP radar sender demo"
```

## Task 3: Rebuild the CMake Skeleton With Tests First

**Files:**
- Create: `CMakeLists.txt`
- Create: `cmake/CompilerWarnings.cmake`
- Create: `cmake/Dependencies.cmake`
- Create: `tests/cli_test.cpp`
- Create: `tests/protocol_test.cpp`
- Create: `tests/packet_builder_test.cpp`
- Create: `tests/iq_generator_test.cpp`
- Create: `tests/xdp_tx_test.cpp`

**Precondition:** Task 1 baseline outcome must be `GO`.

- [ ] **Step 1: Write the failing top-level test target plan**

Add a `CMakeLists.txt` that references a not-yet-existing `demo_tests` target and source files.

- [ ] **Step 2: Configure to verify it fails**

Run: `cmake -S . -B build`
Expected: configure fails because source/test files do not exist yet

- [ ] **Step 3: Add minimal test source stubs**

Create GoogleTest files with one intentionally failing placeholder test each, for example:

```cpp
TEST(ProtocolTest, Placeholder) {
  FAIL() << "protocol not implemented";
}
```

- [ ] **Step 4: Reconfigure and run tests to verify failure**

Run:

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Expected: build succeeds, tests fail on placeholder assertions

- [ ] **Step 5: Replace placeholder failures with real first assertions**

Turn the placeholder tests into real expected contracts for:

- block size multiple of 4
- maximum fragment payload 1440
- demo header size 32
- CLI rejects missing interface and destination fields

- [ ] **Step 6: Commit**

```bash
git add CMakeLists.txt cmake tests
git commit -m "test: add initial build and contract tests"
```

## Task 4: Implement Protocol and IQ Data Core

**Files:**
- Create: `include/demo/protocol.h`
- Create: `src/protocol.cpp`
- Create: `include/demo/iq_generator.h`
- Create: `src/iq_generator.cpp`
- Test: `tests/protocol_test.cpp`
- Test: `tests/iq_generator_test.cpp`

- [ ] **Step 1: Extend tests with failing protocol cases**

Add tests for:

- `block_bytes % 4 == 0`
- fragment count for 1 block and many blocks
- tail fragment length
- `magic/version/flags/reserved` constants
- first/last fragment flag behavior

- [ ] **Step 2: Run protocol tests to verify failure**

Run: `ctest --test-dir build --output-on-failure -R "ProtocolTest|IqGeneratorTest"`
Expected: failures for missing implementation

- [ ] **Step 3: Implement minimal protocol types and helpers**

Define:

```cpp
struct DemoHeader;
struct FragmentPlan;
FragmentPlan plan_fragments(std::uint32_t block_bytes);
std::vector<std::byte> generate_iq_block(std::size_t block_bytes, Pattern pattern);
```

- [ ] **Step 4: Run protocol and generator tests to verify pass**

Run: `ctest --test-dir build --output-on-failure -R "ProtocolTest|IqGeneratorTest"`
Expected: PASS

- [ ] **Step 5: Commit**

```bash
git add include/demo/protocol.h src/protocol.cpp include/demo/iq_generator.h src/iq_generator.cpp tests/protocol_test.cpp tests/iq_generator_test.cpp
git commit -m "feat: add protocol and IQ generation core"
```

## Task 5: Implement Packet Serialization

**Files:**
- Create: `include/demo/packet_builder.h`
- Create: `src/packet_builder.cpp`
- Test: `tests/packet_builder_test.cpp`

- [ ] **Step 1: Write failing packet-builder tests**

Add tests for:

- full Ethernet/IPv4/UDP/DemoHeader serialization length
- IPv4 checksum correctness
- UDP checksum fixed to zero
- full fragment packet length never exceeding IPv4 MTU 1500
- golden-vector bytes for one known fragment

- [ ] **Step 2: Run the packet tests to verify failure**

Run: `ctest --test-dir build --output-on-failure -R PacketBuilderTest`
Expected: FAIL

- [ ] **Step 3: Implement minimal serializer**

Expose helpers such as:

```cpp
SerializedPacket build_packet(const LinkConfig&, const DemoHeader&, std::span<const std::byte> payload);
std::uint16_t ipv4_checksum(std::span<const std::byte> header);
```

- [ ] **Step 4: Run the packet tests to verify pass**

Run: `ctest --test-dir build --output-on-failure -R PacketBuilderTest`
Expected: PASS

- [ ] **Step 5: Commit**

```bash
git add include/demo/packet_builder.h src/packet_builder.cpp tests/packet_builder_test.cpp
git commit -m "feat: add packet serialization"
```

## Task 6: Implement CLI and Runtime Configuration

**Files:**
- Create: `include/demo/cli.h`
- Create: `src/cli.cpp`
- Test: `tests/cli_test.cpp`

- [ ] **Step 1: Write failing CLI tests**

Cover:

- required `--ifname`, `--queue-id`, `--src-mac`, `--dst-mac`, `--src-ip`, `--dst-ip`, `--src-port`, `--dst-port`
- `--target-gbps` and `--target-pps` mutual exclusion
- `--block-bytes` upper bound and multiple-of-4 rule
- required `--blocks-per-burst`, `--burst-size`, `--cpu`, `--duration-sec`, `--stats-interval-ms`, `--pattern`
- default best-effort mode when no rate target is provided
- `--require-zero-copy` default-on behavior unless an explicit opt-out is later introduced

- [ ] **Step 2: Run CLI tests to verify failure**

Run: `ctest --test-dir build --output-on-failure -R CliTest`
Expected: FAIL

- [ ] **Step 3: Implement the minimal parser**

Define:

```cpp
struct RuntimeOptions;
RuntimeOptions parse_args(int argc, char** argv);
```

Ensure `RuntimeOptions` includes every CLI field frozen in the spec.

- [ ] **Step 4: Run CLI tests to verify pass**

Run: `ctest --test-dir build --output-on-failure -R CliTest`
Expected: PASS

- [ ] **Step 5: Commit**

```bash
git add include/demo/cli.h src/cli.cpp tests/cli_test.cpp
git commit -m "feat: add runtime CLI parsing"
```

## Task 7: Implement Stats and Pacing Logic

**Files:**
- Create: `include/demo/stats.h`
- Create: `src/stats.cpp`
- Modify: `tests/packet_builder_test.cpp`
- Create/Modify: `tests/protocol_test.cpp`

- [ ] **Step 1: Write failing pacing tests**

Add tests for:

- best-effort mode produces no sleep target
- `target_pps` burst interval calculation
- `target_gbps` burst interval based on actual burst bytes
- mixed full and tail fragment burst accounting

- [ ] **Step 2: Run the tests to verify failure**

Run: `ctest --test-dir build --output-on-failure -R "ProtocolTest|PacketBuilderTest"`
Expected: FAIL on new pacing assertions

- [ ] **Step 3: Implement pacing and stats primitives**

Define:

```cpp
struct BurstAccounting;
std::chrono::nanoseconds target_interval_for_burst(const RuntimeOptions&, const BurstAccounting&);
class StatsCollector;
```

- [ ] **Step 4: Run the tests to verify pass**

Run: `ctest --test-dir build --output-on-failure -R "ProtocolTest|PacketBuilderTest"`
Expected: PASS

- [ ] **Step 5: Commit**

```bash
git add include/demo/stats.h src/stats.cpp tests/protocol_test.cpp tests/packet_builder_test.cpp
git commit -m "feat: add pacing and stats core"
```

## Task 8: Implement AF_XDP TX Wrapper

**Files:**
- Create: `include/demo/xdp_tx.h`
- Create: `src/xdp_tx.cpp`
- Test: `tests/xdp_tx_test.cpp`

- [ ] **Step 1: Write failing AF_XDP wrapper tests**

Cover with injectable interfaces or mocks:

- configuration carries `2048` frame size and `4096` frame count
- configuration carries `UMEM headroom = 0`
- configuration carries `fill ring size = 0`
- configuration carries `completion ring size = 2048`
- configuration carries `tx ring size = 2048`
- zero-copy required path rejects unsupported mode
- bad interface / bad queue error propagation
- TX ring exhaustion increments backpressure path
- no-free-frame path increments backpressure path
- zero-copy rejection returns a readable error message or code that can be surfaced by the runtime

- [ ] **Step 2: Run XDP wrapper tests to verify failure**

Run: `ctest --test-dir build --output-on-failure -R XdpTxTest`
Expected: FAIL

- [ ] **Step 3: Implement the minimal wrapper**

Define:

```cpp
struct XdpTxConfig;
class XdpTxSocket;
```

Expose methods for:

- setup
- submit burst
- poll completions
- report counters

- [ ] **Step 4: Run XDP wrapper tests to verify pass**

Run: `ctest --test-dir build --output-on-failure -R XdpTxTest`
Expected: PASS

- [ ] **Step 5: Commit**

```bash
git add include/demo/xdp_tx.h src/xdp_tx.cpp tests/xdp_tx_test.cpp
git commit -m "feat: add AF_XDP transmit wrapper"
```

## Task 8A: Add Minimal XDP Attach Program If Required By Baseline Host

**Files:**
- Create: `src/xdp_prog.c`
- Modify: `CMakeLists.txt`
- Modify: `scripts/setup_af_xdp.sh`
- Modify: `tests/xdp_tx_test.cpp`

- [ ] **Step 1: Write a failing decision test or setup-path contract**

Document and test the host decision:

- if the baseline host can bind AF_XDP TX without an explicit XDP program, skip attach
- if the baseline host requires an attachable XDP program, the build and setup scripts must provide it

- [ ] **Step 2: Run the setup-path test to verify failure**

Run: `ctest --test-dir build --output-on-failure -R XdpTxTest`
Expected: FAIL on missing attach-path handling

- [ ] **Step 3: Implement the minimal XDP program build path**

Add a tiny XDP program source and build hook, and make `scripts/setup_af_xdp.sh` able to load/attach it when the baseline host requires that path.

- [ ] **Step 4: Verify the attach decision path**

Run baseline-aware checks so the implementation proves one of two states:

- attach path is available and works
- attach path is not needed on this host and is explicitly skipped

- [ ] **Step 5: Commit**

```bash
git add src/xdp_prog.c CMakeLists.txt scripts/setup_af_xdp.sh tests/xdp_tx_test.cpp
git commit -m "feat: add minimal XDP attach path"
```

## Task 9: Implement Main Sender Loop and Scripts

**Files:**
- Create: `src/main.cpp`
- Create: `scripts/setup_af_xdp.sh`
- Create: `scripts/run_demo.sh`
- Create: `docs/runtime.md`

- [ ] **Step 1: Write a failing smoke test or manual run contract**

Document expected runtime invocation:

```bash
./build/demo_sender \
  --ifname ethX \
  --queue-id 0 \
  --src-mac 00:11:22:33:44:55 \
  --dst-mac 66:77:88:99:aa:bb \
  --src-ip 192.168.10.1 \
  --dst-ip 192.168.10.2 \
  --src-port 9999 \
  --dst-port 9999 \
  --block-bytes 1048576 \
  --blocks-per-burst 1 \
  --burst-size 32 \
  --cpu 2 \
  --duration-sec 30 \
  --stats-interval-ms 1000 \
  --pattern counter \
  --require-zero-copy \
  --target-gbps 10
```

- [ ] **Step 2: Run the binary build to verify missing symbol or main failure**

Run: `cmake --build build`
Expected: fail or incomplete because `main.cpp` and integration wiring are not finished

- [ ] **Step 3: Implement the sender loop**

Wire:

- parse CLI
- generate IQ block(s)
- plan fragments
- serialize packets
- submit bursts through `XdpTxSocket`
- apply pacing
- print stats periodically

- [ ] **Step 4: Add setup and run scripts**

`scripts/setup_af_xdp.sh` should:

- check required commands
- inspect NIC/driver facts
- warn if privileges or zero-copy prerequisites are missing

`scripts/run_demo.sh` should wrap one canonical sender invocation.

- [ ] **Step 5: Run the local build and smoke checks**

Run:

```bash
cmake --build build
ctest --test-dir build --output-on-failure
```

Expected: all unit tests pass; runtime scripts exist and are syntax-valid

- [ ] **Step 6: Commit**

```bash
git add src/main.cpp scripts/setup_af_xdp.sh scripts/run_demo.sh docs/runtime.md
git commit -m "feat: wire sender runtime"
```

## Task 10: End-to-End Reassembly Validation

**Files:**
- Modify: `tests/protocol_test.cpp`
- Modify: `tests/packet_builder_test.cpp`
- Modify/Create: `tests/xdp_tx_test.cpp`
- Create: `tests/reassembly_fixture.h`
- Create: `tests/reassembly_fixture.cpp`

- [ ] **Step 1: Write a failing reassembly test**

Add a test that feeds a generated sequence of fragments for one block into a minimal test reassembler and asserts:

- all fragments received reconstruct the original block
- missing fragment triggers incomplete result
- out-of-order arrival is still accepted if all fragments arrive

- [ ] **Step 2: Run the reassembly tests to verify failure**

Run: `ctest --test-dir build --output-on-failure -R "ProtocolTest|PacketBuilderTest|XdpTxTest"`
Expected: FAIL

- [ ] **Step 3: Add the minimal test-only reassembly fixture**

Keep it test-only; do not turn the sender into a receiver product. The fixture must expose deterministic APIs for:

- append fragment
- detect duplicate fragment
- detect missing fragment
- report completion
- rebuild original block bytes

- [ ] **Step 4: Run the tests to verify pass**

Run: `ctest --test-dir build --output-on-failure -R "ProtocolTest|PacketBuilderTest|XdpTxTest"`
Expected: PASS

- [ ] **Step 5: Commit**

```bash
git add tests/reassembly_fixture.h tests/reassembly_fixture.cpp tests/protocol_test.cpp tests/packet_builder_test.cpp tests/xdp_tx_test.cpp
git commit -m "test: add fragment reassembly validation"
```

## Task 11: Final Verification and Evidence Capture

**Files:**
- Modify: `docs/runtime.md`
- Modify: `docs/baselines/2026-03-23-af-xdp-host-baseline.md`
- Modify: `README.md`

- [ ] **Step 1: Re-read the baseline against the implemented constraints**

Confirm that the implementation still matches the host facts and call out any design deviations.

- [ ] **Step 2: Run the full verification suite**

Run:

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
bash -n scripts/collect_platform_baseline.sh
bash -n scripts/setup_af_xdp.sh
bash -n scripts/run_demo.sh
```

Expected: build succeeds, tests pass, scripts are shell-valid

- [ ] **Step 3: Capture runtime evidence**

If the host baseline says AF_XDP is viable, run one bounded sender invocation and record:

- whether zero-copy setup succeeds
- NIC/interface used
- observed stats output
- any backpressure or permission errors

If the host baseline says AF_XDP is not yet viable, record that explicitly instead of forcing runtime execution.

- [ ] **Step 4: Update docs with evidence**

Document:

- final build requirements
- actual verified host baseline
- verified commands
- known limitations

- [ ] **Step 5: Commit**

```bash
git add README.md docs/runtime.md docs/baselines/2026-03-23-af-xdp-host-baseline.md
git commit -m "docs: record verification evidence"
```

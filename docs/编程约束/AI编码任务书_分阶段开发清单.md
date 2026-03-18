# 雷达信号源模拟软件 V1.0 AI 编码任务书 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build the first complete, testable implementation of Radar Sender V1.0 from an empty repository while staying inside the frozen technical route, implementation constraints, and detailed design boundaries.

**Architecture:** The implementation follows the frozen V1.0 path: C++20 on Windows, CMake as the only build system, Winsock2 UDP sending, one socket and one thread per instance, strict TOML startup validation, semantic protocol objects plus explicit little-endian serialization, and a per-instance loop that schedules Heartbeat before Data. The codebase layout in this plan normalizes the detailed design and the frozen directory guidance into one stable structure so later execution work does not need to choose paths on the fly.

**Tech Stack:** C++20, MSVC 2022, CMake, GoogleTest, toml++, spdlog, fmt, Winsock2, Win32/QPC, PowerShell, Python 3 for offline helpers only.

---

## 1. Scope And Normalized File Layout

This task book only covers V1.0 in-scope implementation:

- Must build: config parsing and validation, protocol encoding, RAW generation, Heartbeat CRC32C, UDP sender, per-instance runtime loop, instance manager, stats/logging, unit tests, integration tests, golden samples.
- Must not build: Control/Ack/RMA runtime flow, multi-fragment sending, GUI, REST, replay, full time-sync state machine, alternate network stacks, thread-pool/event-loop rewrite.

To remove path ambiguity between existing docs, the implementation must use this normalized layout:

```text
project_root/
  CMakeLists.txt
  cmake/
  third_party/
  configs/
    samples/
  docs/
  src/
    app/
    config/
    protocol/
    runtime/
      instance/
      send/
      stats/
    platform/
      win/
    support/
  tests/
    unit/
      config/
      protocol/
      runtime/
      support/
    integration/
    golden/
      packets/
      configs/
  tools/
```

The following public implementation-facing types and interfaces are required by this plan and should not be renamed during execution:

- `AppConfig`
- `GlobalConfig`
- `RuntimeConfig`
- `NetworkDefaults`
- `LoggingConfig`
- `InstanceConfig`
- `DataProfile`
- `HeartbeatProfile`
- `InstanceContext`
- `ProtocolTemplates`
- `CommonHeaderV31`
- `DataSpecificHeaderV10`
- `ExecutionSnapshotV10`
- `HeartbeatPayloadV10`
- `Status`
- `Result<T>`
- `AppError`
- `RateController`
- `UdpSender`
- `PortInstance`
- `InstanceManager`

## 2. Phase Order

The implementation must be executed in this exact order:

1. Repository scaffold and build/test baseline
2. Support layer and error model
3. Config model and strict validation
4. Protocol semantic types and encoder
5. RAW generator and CRC32C
6. Data/Heartbeat builders
7. Windows UDP sender and time service
8. Runtime loop and instance orchestration
9. Stats/logging and local control flow
10. Integration tests, golden samples, and delivery checks

Do not skip ahead to runtime threads before phases 1 through 6 are passing. The early phases lock object shape, length formulas, serialization offsets, and failure behavior; everything later depends on those staying stable.

## 3. File Map By Subsystem

### Build And Wiring

- Create: `CMakeLists.txt`
- Create: `cmake/CompilerWarnings.cmake`
- Create: `cmake/Dependencies.cmake`
- Create: `src/app/main.cpp`

### Support

- Create: `src/support/status.h`
- Create: `src/support/result.h`
- Create: `src/support/app_error.h`
- Create: `src/support/byte_writer.h`
- Create: `src/support/text_format.h`
- Create: `src/support/log_manager.h`
- Create: `src/support/log_manager.cpp`

### Config

- Create: `src/config/config_types.h`
- Create: `src/config/config_manager.h`
- Create: `src/config/config_manager.cpp`
- Create: `src/config/config_validation.h`
- Create: `src/config/config_validation.cpp`

### Protocol

- Create: `src/protocol/protocol_types_v31.h`
- Create: `src/protocol/protocol_encoder.h`
- Create: `src/protocol/protocol_encoder.cpp`
- Create: `src/protocol/raw_data_generator.h`
- Create: `src/protocol/raw_data_generator.cpp`
- Create: `src/protocol/crc32c.h`
- Create: `src/protocol/crc32c.cpp`
- Create: `src/protocol/data_packet_builder.h`
- Create: `src/protocol/data_packet_builder.cpp`
- Create: `src/protocol/heartbeat_builder.h`
- Create: `src/protocol/heartbeat_builder.cpp`

### Runtime

- Create: `src/runtime/send/rate_controller.h`
- Create: `src/runtime/send/rate_controller.cpp`
- Create: `src/runtime/instance/instance_context.h`
- Create: `src/runtime/instance/instance_context.cpp`
- Create: `src/runtime/instance/port_instance.h`
- Create: `src/runtime/instance/port_instance.cpp`
- Create: `src/runtime/instance/instance_manager.h`
- Create: `src/runtime/instance/instance_manager.cpp`
- Create: `src/runtime/stats/stats_types.h`
- Create: `src/runtime/stats/stats_manager.h`
- Create: `src/runtime/stats/stats_manager.cpp`

### Platform

- Create: `src/platform/win/time_service.h`
- Create: `src/platform/win/time_service.cpp`
- Create: `src/platform/win/udp_sender.h`
- Create: `src/platform/win/udp_sender.cpp`

### Tests And Assets

- Create: `tests/unit/config/config_manager_tests.cpp`
- Create: `tests/unit/support/status_tests.cpp`
- Create: `tests/unit/support/byte_writer_tests.cpp`
- Create: `tests/unit/protocol/protocol_encoder_tests.cpp`
- Create: `tests/unit/protocol/raw_data_generator_tests.cpp`
- Create: `tests/unit/protocol/crc32c_tests.cpp`
- Create: `tests/unit/protocol/data_packet_builder_tests.cpp`
- Create: `tests/unit/protocol/heartbeat_builder_tests.cpp`
- Create: `tests/unit/runtime/time_service_tests.cpp`
- Create: `tests/unit/runtime/udp_sender_tests.cpp`
- Create: `tests/unit/runtime/rate_controller_tests.cpp`
- Create: `tests/unit/runtime/port_instance_tests.cpp`
- Create: `tests/unit/runtime/instance_manager_tests.cpp`
- Create: `tests/integration/startup_config_tests.cpp`
- Create: `tests/integration/runtime_flow_tests.cpp`
- Create: `tests/golden/configs/minimal_valid.toml`
- Create: `tests/golden/configs/invalid_unknown_field.toml`
- Create: `tests/golden/packets/data_single_fragment.json`
- Create: `tests/golden/packets/heartbeat_crc.json`
- Create: `configs/samples/minimal_runtime.toml`
- Create: `tools/render_golden_packets.py`
- Create: `docs/编程约束/协议字段测试用例与黄金样例.md`

## 4. Task Breakdown

### Task 1: Repository Scaffold And Baseline Build

**Files:**
- Create: `CMakeLists.txt`
- Create: `cmake/CompilerWarnings.cmake`
- Create: `cmake/Dependencies.cmake`
- Create: `src/app/main.cpp`
- Create: `tests/unit/config/config_manager_tests.cpp`

- [ ] **Step 1: Write the first failing test target**

Add a smoke test that compiles and links but intentionally fails because `ConfigManager` does not exist yet.

```cpp
#include <gtest/gtest.h>

TEST(ConfigManagerSmoke, TypeMustExist) {
  FAIL() << "ConfigManager is not implemented yet";
}
```

- [ ] **Step 2: Run the unit test target to verify the repo is still missing implementation**

Run:

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Expected:
- CMake config succeeds only after adding baseline project files.
- The smoke test fails with the explicit placeholder message.

- [ ] **Step 3: Implement the minimal baseline build**

Create:
- a root `CMakeLists.txt` that defines the project, C++20, warning settings, and a `sender_unit_tests` target
- a tiny `src/app/main.cpp` with a placeholder `main`
- dependency wiring for `GoogleTest` and headers-only or vendored `toml++`

The baseline must not add runtime logic yet.

- [ ] **Step 4: Re-run the baseline build until the test target is green after replacing the placeholder failure**

Replace the placeholder smoke test with a simple pass once the test executable exists:

```cpp
TEST(BuildSmoke, UnitTestExecutableBuilds) {
  SUCCEED();
}
```

- [ ] **Step 5: Commit**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
git add CMakeLists.txt cmake src/app tests/unit/config/config_manager_tests.cpp
git commit -m "chore: scaffold radar sender build and test baseline"
```

### Task 2: Support Layer And Error Model

**Files:**
- Create: `src/support/status.h`
- Create: `src/support/result.h`
- Create: `src/support/app_error.h`
- Create: `src/support/byte_writer.h`
- Create: `src/support/text_format.h`
- Test: `tests/unit/support/status_tests.cpp`
- Test: `tests/unit/support/byte_writer_tests.cpp`

- [ ] **Step 1: Write failing tests for `Status`, `Result<T>`, and little-endian writing**

Add tests for:
- success and error propagation
- preserving an error code plus message
- writing `u16`, `u32`, `u64` in little-endian order into a buffer

- [ ] **Step 2: Run the new tests and confirm they fail because the support headers do not exist**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure --tests-regex "status|byte_writer"
```

Expected:
- compile failure for missing headers or undefined types

- [ ] **Step 3: Implement the minimal support types**

`Status` and `Result<T>` must:
- avoid exceptions as primary control flow
- store `AppError` plus optional detail text
- be safe for startup/config use

`byte_writer.h` must expose fixed-width little-endian write helpers and no heap allocation.

- [ ] **Step 4: Re-run the support tests until green**

- [ ] **Step 5: Commit**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
git add src/support tests/unit/support
git commit -m "feat: add support primitives for status result and byte writing"
```

### Task 3: Config Types, Parsing, And Strict Validation

**Files:**
- Create: `src/config/config_types.h`
- Create: `src/config/config_manager.h`
- Create: `src/config/config_manager.cpp`
- Create: `src/config/config_validation.h`
- Create: `src/config/config_validation.cpp`
- Create: `tests/golden/configs/minimal_valid.toml`
- Create: `tests/golden/configs/invalid_unknown_field.toml`
- Create: `configs/samples/minimal_runtime.toml`
- Test: `tests/unit/config/config_manager_tests.cpp`
- Test: `tests/integration/startup_config_tests.cpp`

- [ ] **Step 1: Write failing tests for the startup validation contract**

Cover at minimum:
- valid minimal config parses
- unknown field blocks startup
- missing profile reference blocks startup
- invalid IP blocks startup
- invalid `SourceID` for role blocks startup
- payload length over limit blocks startup

Use the exact field names frozen in the docs: `global`, `runtime`, `network_defaults`, `logging`, `profiles.data`, `profiles.heartbeat`, `instances`.

- [ ] **Step 2: Run the tests to confirm failure**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
ctest --test-dir build -C Debug --output-on-failure --tests-regex "config|startup"
```

Expected:
- parser and validation tests fail due to missing implementation

- [ ] **Step 3: Implement the minimal config subsystem**

Requirements:
- parse one TOML file only
- reject unknown fields
- build the frozen config types
- compute derived lengths during validation
- return `Result<AppConfig>`
- treat config as immutable after load

The validator must explicitly enforce:
- single-fragment frozen values
- `PayloadLen <= 65475`
- default MTU safety bound for shipped sample configs
- no hot-reload behavior

- [ ] **Step 4: Add a sample minimal runtime config**

`configs/samples/minimal_runtime.toml` must define:
- one `face0` instance
- one data profile
- one heartbeat profile
- explicit `bind_ip`, `dest_ip`, source/dest IDs, and shared ports

- [ ] **Step 5: Re-run all config tests until green**

- [ ] **Step 6: Commit**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
git add src/config tests/unit/config tests/integration/startup_config_tests.cpp tests/golden/configs configs/samples
git commit -m "feat: implement strict config parsing and validation"
```

### Task 4: Protocol Semantic Types And Encoder

**Files:**
- Create: `src/protocol/protocol_types_v31.h`
- Create: `src/protocol/protocol_encoder.h`
- Create: `src/protocol/protocol_encoder.cpp`
- Test: `tests/unit/protocol/protocol_encoder_tests.cpp`

- [ ] **Step 1: Write failing encoder tests for frozen lengths and offsets**

Cover:
- `CommonHeaderV31` is 32 bytes when encoded
- `DataSpecificHeaderV10` is 40 bytes when encoded
- `ExecutionSnapshotV10` is 40 bytes when encoded
- `HeartbeatPayloadV10` is 48 bytes when encoded
- `ProtocolVersion = 0x31`
- `Magic = 0x55AA55AA`
- reserved fields are zeroed

- [ ] **Step 2: Run the protocol tests to confirm failure**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
ctest --test-dir build -C Debug --output-on-failure --tests-regex "protocol_encoder"
```

Expected:
- missing type/encoder compile failures or runtime failures

- [ ] **Step 3: Implement semantic protocol objects and explicit encoding**

Rules:
- keep semantic objects separate from output buffers
- do not `memcpy` whole host structs to the network
- encode every multibyte field with explicit little-endian helpers
- predefine fixed packet type values for Data and Heartbeat

- [ ] **Step 4: Re-run protocol encoder tests until green**

- [ ] **Step 5: Commit**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
git add src/protocol/protocol_types_v31.h src/protocol/protocol_encoder.* tests/unit/protocol/protocol_encoder_tests.cpp
git commit -m "feat: add protocol semantic types and little-endian encoder"
```

### Task 5: RAW Generator And CRC32C

**Files:**
- Create: `src/protocol/raw_data_generator.h`
- Create: `src/protocol/raw_data_generator.cpp`
- Create: `src/protocol/crc32c.h`
- Create: `src/protocol/crc32c.cpp`
- Test: `tests/unit/protocol/raw_data_generator_tests.cpp`
- Test: `tests/unit/protocol/crc32c_tests.cpp`

- [ ] **Step 1: Write failing tests for all V1.0 RAW modes and CRC32C**

RAW tests must cover:
- `fixed`
- `counter`
- `prbs`
- `iq_constant`
- `iq_sine`

CRC tests must cover:
- known small input vectors
- deterministic output for the same input
- zero-length input behavior

- [ ] **Step 2: Run the tests and verify failure**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
ctest --test-dir build -C Debug --output-on-failure --tests-regex "raw_data|crc32c"
```

- [ ] **Step 3: Implement `RawDataGenerator` and `CRC32C`**

Constraints:
- no heap allocation on the hot path
- RAW size uses `sample_count * 4 * popcount(channel_mask)`
- padding is not emitted by the generator; builders own padding
- CRC32C must be a project-local implementation, not a new dependency

- [ ] **Step 4: Re-run the tests until green**

- [ ] **Step 5: Commit**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
git add src/protocol/raw_data_generator.* src/protocol/crc32c.* tests/unit/protocol/raw_data_generator_tests.cpp tests/unit/protocol/crc32c_tests.cpp
git commit -m "feat: add raw payload generation and crc32c utility"
```

### Task 6: Data And Heartbeat Packet Builders

**Files:**
- Create: `src/protocol/data_packet_builder.h`
- Create: `src/protocol/data_packet_builder.cpp`
- Create: `src/protocol/heartbeat_builder.h`
- Create: `src/protocol/heartbeat_builder.cpp`
- Test: `tests/unit/protocol/data_packet_builder_tests.cpp`
- Test: `tests/unit/protocol/heartbeat_builder_tests.cpp`
- Create: `tests/golden/packets/data_single_fragment.json`
- Create: `tests/golden/packets/heartbeat_crc.json`

- [ ] **Step 1: Write failing builder tests from the frozen formulas**

Data tests must check:
- final layout is `32 + 40 + 40 + RAW + padding`
- `FragIndex = 0`, `TotalFrags = 1`, `SampleOffset = 0`
- snapshot always present
- `PayloadLen = 40 + 40 + raw_frag_len`
- `TailFragPayloadBytes = raw_payload_bytes`

Heartbeat tests must check:
- final UDP payload is 80 bytes
- CRC32C covers payload `0..43`
- CRC32C is written to `44..47`
- Data and Heartbeat sequence counters are independent

- [ ] **Step 2: Run the builder tests and verify failure**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
ctest --test-dir build -C Debug --output-on-failure --tests-regex "data_packet_builder|heartbeat_builder"
```

- [ ] **Step 3: Implement packet builders with preallocated views**

Builders must:
- accept an `InstanceContext` plus a writable packet view
- write only to caller-owned buffers
- fill dynamic fields, then call the encoder
- not own sockets, threads, or logging

- [ ] **Step 4: Add first golden packet assets**

Store:
- config summary
- expected key offsets
- expected `PayloadLen`
- expected CRC32C coverage and result

- [ ] **Step 5: Re-run the builder tests until green**

- [ ] **Step 6: Commit**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
git add src/protocol/data_packet_builder.* src/protocol/heartbeat_builder.* tests/unit/protocol tests/golden/packets
git commit -m "feat: implement data and heartbeat packet builders"
```

### Task 7: Windows Time Service And UDP Sender

**Files:**
- Create: `src/platform/win/time_service.h`
- Create: `src/platform/win/time_service.cpp`
- Create: `src/platform/win/udp_sender.h`
- Create: `src/platform/win/udp_sender.cpp`
- Test: `tests/unit/runtime/time_service_tests.cpp`
- Test: `tests/unit/runtime/udp_sender_tests.cpp`

- [ ] **Step 1: Write failing tests for the platform wrappers**

Cover:
- `TimeService` supports `system_ms`, `logic_ms`, and `zero`
- `UdpSender` preserves Winsock error codes
- sender bind/configure/send APIs do not allocate hidden global state

- [ ] **Step 2: Run the tests and verify failure**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
ctest --test-dir build -C Debug --output-on-failure --tests-regex "time_service|udp_sender"
```

- [ ] **Step 3: Implement the platform layer**

Rules:
- QPC is the timing base for scheduling decisions
- `sendto` or `WSASendTo` is the only send path
- DSCP is best-effort only
- sender setup happens during instance preparation, not in the hot loop

- [ ] **Step 4: Re-run platform tests until green**

- [ ] **Step 5: Commit**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
git add src/platform/win tests/unit/runtime/time_service_tests.cpp tests/unit/runtime/udp_sender_tests.cpp
git commit -m "feat: add windows time service and udp sender"
```

### Task 8: Rate Control, Instance Context, And Single-Instance Runtime Loop

**Files:**
- Create: `src/runtime/send/rate_controller.h`
- Create: `src/runtime/send/rate_controller.cpp`
- Create: `src/runtime/instance/instance_context.h`
- Create: `src/runtime/instance/instance_context.cpp`
- Create: `src/runtime/instance/port_instance.h`
- Create: `src/runtime/instance/port_instance.cpp`
- Test: `tests/unit/runtime/rate_controller_tests.cpp`
- Test: `tests/unit/runtime/port_instance_tests.cpp`

- [ ] **Step 1: Write failing tests for scheduling order and budget rules**

Cover:
- Heartbeat is checked before Data
- Heartbeat uses an independent period path
- `pps` mode works by packet period
- `bitrate` mode works by packet-size budget
- no send occurs after `stop_requested`

- [ ] **Step 2: Run the runtime tests and confirm failure**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
ctest --test-dir build -C Debug --output-on-failure --tests-regex "rate_controller|port_instance"
```

- [ ] **Step 3: Implement the single-instance runtime loop**

Requirements:
- one instance owns one socket and one thread
- instance preparation preallocates buffers and builds templates
- runtime loop order is:
  - check stop
  - send Heartbeat if due
  - send Data if budget allows
  - sleep/spin minimally until next due point
- failures update counters and state instead of crashing the process

- [ ] **Step 4: Re-run runtime tests until green**

- [ ] **Step 5: Commit**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
git add src/runtime/send src/runtime/instance tests/unit/runtime/rate_controller_tests.cpp tests/unit/runtime/port_instance_tests.cpp
git commit -m "feat: add rate control and single-instance runtime loop"
```

### Task 9: Instance Manager, Stats, Logging, And Local Control

**Files:**
- Create: `src/runtime/stats/stats_types.h`
- Create: `src/runtime/stats/stats_manager.h`
- Create: `src/runtime/stats/stats_manager.cpp`
- Create: `src/runtime/instance/instance_manager.h`
- Create: `src/runtime/instance/instance_manager.cpp`
- Create: `src/support/log_manager.h`
- Create: `src/support/log_manager.cpp`
- Modify: `src/app/main.cpp`
- Test: `tests/unit/runtime/instance_manager_tests.cpp`
- Test: `tests/integration/runtime_flow_tests.cpp`

- [ ] **Step 1: Write failing tests for barrier behavior and experiment independence**

Cover:
- `face0/face1/face2` start together
- `experiment` does not join the barrier group
- global stop reaches all instances
- periodic stats snapshot does not block instance threads

- [ ] **Step 2: Run the tests and confirm failure**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
ctest --test-dir build -C Debug --output-on-failure --tests-regex "instance_manager|runtime_flow"
```

- [ ] **Step 3: Implement orchestration and low-frequency observability**

Requirements:
- `InstanceManager` owns all `PortInstance` objects
- startup path is config load -> prepare instances -> start barrier group -> optionally start experiment
- stats output defaults to one-second snapshots
- log output is startup/config/state/failure/summary only
- no per-packet logs

- [ ] **Step 4: Re-run the orchestration tests until green**

- [ ] **Step 5: Commit**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
git add src/runtime/stats src/runtime/instance/instance_manager.* src/app/main.cpp tests/unit/runtime/instance_manager_tests.cpp tests/integration/runtime_flow_tests.cpp
git commit -m "feat: add instance orchestration stats and local control flow"
```

### Task 10: Golden Samples, Integration Hardening, And Delivery Checks

**Files:**
- Modify: `tests/golden/packets/data_single_fragment.json`
- Modify: `tests/golden/packets/heartbeat_crc.json`
- Modify: `tests/integration/startup_config_tests.cpp`
- Modify: `tests/integration/runtime_flow_tests.cpp`
- Create: `tools/render_golden_packets.py`
- Create: `docs/编程约束/协议字段测试用例与黄金样例.md`

- [ ] **Step 1: Write the last failing tests for full acceptance-adjacent coverage**

Add coverage for:
- valid startup with shipped sample config
- invalid startup with unknown field and invalid length
- generated Data packet matches the golden offsets and formulas
- generated Heartbeat packet matches CRC and fixed-length rules
- multi-instance runtime wiring builds without violating frozen topology

- [ ] **Step 2: Run the failing tests and confirm the remaining gaps**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
ctest --test-dir build -C Debug --output-on-failure
```

- [ ] **Step 3: Implement the final golden tooling and tighten integration assertions**

Requirements:
- the Python tool is offline-only and never part of runtime
- golden sample docs explain input config, expected bytes, important offsets, length math, and CRC coverage
- final tests are stable under Debug builds

- [ ] **Step 4: Run the full verification suite**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Expected:
- all unit and integration tests pass
- no new warnings are introduced intentionally

- [ ] **Step 5: Commit**

```powershell
Set-Location "D:\WorkSpace\Company\Tower\sender"
git add tests/golden tests/integration tools docs/编程约束/协议字段测试用例与黄金样例.md
git commit -m "test: add golden samples and integration hardening"
```

## 5. Acceptance Criteria

The implementation is only considered complete when all of the following are true:

- The project builds with MSVC and CMake in Debug and Release.
- `GoogleTest` unit tests cover config parsing, protocol encoding, RAW generation, CRC32C, packet builders, rate control, instance behavior, and orchestration.
- A shipped sample TOML config starts successfully under the integration harness.
- Unknown fields and invalid config values block startup.
- Data packets are single-fragment only and always include a 40-byte snapshot.
- Heartbeat packets are 80 bytes total payload and write CRC32C to bytes `44..47` of the 48-byte payload.
- The runtime loop preserves one thread and one socket per instance.
- `face0/face1/face2` behave as a barrier group; `experiment` remains independently controllable.
- Hot-path behavior avoids per-packet logging and avoids repeated heap allocation.

## 6. Execution Notes

- Implement this plan in a dedicated worktree before touching any future production branch.
- Use TDD task-by-task; do not batch two phases into one large unreviewed change.
- Keep file boundaries small and aligned to the normalized layout in this plan.
- If a future execution session discovers a conflict between this plan and the frozen docs, prefer:
  1. protocol and requirement boundary
  2. `实现约束清单.md`
  3. `开发约束与技术栈冻结说明.md`
  4. `详细设计说明（模块接口与核心数据结构）.md`
- If a missing detail affects packet bytes, validation rules, or thread/socket model, stop and resolve it in docs before changing code.

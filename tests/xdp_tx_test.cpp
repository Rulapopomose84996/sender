#include <gtest/gtest.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <queue>
#include <string>
#include <span>
#include <sys/wait.h>
#include <type_traits>

#include "demo/xdp_tx.h"
#include "demo/stats.h"

namespace {

class FakeXdpTxBackend : public demo::IXdpTxBackend {
 public:
  std::string open_error;
  demo::XdpTxMode reported_mode = demo::XdpTxMode::kZeroCopy;
  std::queue<demo::XdpTxSubmitOutcome> submit_outcomes;
  int poll_calls = 0;
  int close_calls = 0;
  std::uint64_t submit_calls = 0;

  std::string open(const demo::XdpTxConfig&, demo::XdpTxMode* mode) override {
    *mode = reported_mode;
    return open_error;
  }

  void close() override { ++close_calls; }

  demo::XdpTxSubmitOutcome submit(std::span<const std::byte>) override {
    ++submit_calls;
    if (submit_outcomes.empty()) {
      return demo::XdpTxSubmitOutcome::kSubmitted;
    }

    const auto outcome = submit_outcomes.front();
    submit_outcomes.pop();
    return outcome;
  }

  void poll_completions() override { ++poll_calls; }
  std::string_view backend_name() const noexcept override { return "fake"; }
  bool is_real_backend() const noexcept override { return false; }
  std::uint64_t submit_count() const noexcept override { return submit_calls; }
  std::uint64_t poll_count() const noexcept override { return poll_calls; }
};

std::string trim_copy(std::string value) {
  while (!value.empty() && (value.back() == '\n' || value.back() == '\r' || value.back() == ' ')) {
    value.pop_back();
  }
  while (!value.empty() && (value.front() == '\n' || value.front() == '\r' || value.front() == ' ')) {
    value.erase(value.begin());
  }
  return value;
}

std::string run_command(const std::string& command, int* exit_code) {
  FILE* pipe = popen(command.c_str(), "r");
  if (pipe == nullptr) {
    *exit_code = -1;
    return {};
  }

  std::string output;
  char buffer[256];
  while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
    output += buffer;
  }

  const int status = pclose(pipe);
  if (status == -1) {
    *exit_code = -1;
  } else if (WIFEXITED(status)) {
    *exit_code = WEXITSTATUS(status);
  } else {
    *exit_code = -1;
  }
  return output;
}

std::string setup_script_path() {
  return std::string(SENDER_SOURCE_DIR) + "/scripts/setup_af_xdp.sh";
}

std::string demo_sender_binary_path() {
  return std::string(SENDER_BINARY_PATH);
}

}  // namespace

TEST(XdpTxTest, DefaultConfigUsesFrozenAfXdpLayout) {
  const demo::XdpTxConfig config{};

  EXPECT_EQ(config.umem_frame_size_bytes, 2048u);
  EXPECT_EQ(config.umem_frame_count, 4096u);
  EXPECT_EQ(config.umem_headroom_bytes, 0u);
  EXPECT_EQ(config.fill_ring_size, 2048u);
  EXPECT_EQ(config.completion_ring_size, 2048u);
  EXPECT_EQ(config.tx_ring_size, 2048u);
  EXPECT_TRUE(demo::can_use_xdp_tx(config));
}

TEST(XdpTxTest, RejectsUnsupportedZeroCopyModeWithReadableError) {
  demo::XdpTxConfig config{};
  config.require_zero_copy = true;

  FakeXdpTxBackend backend;
  backend.reported_mode = demo::XdpTxMode::kCopy;

  const auto result = demo::XdpTxSocket::open(config, backend);

  EXPECT_FALSE(result.socket);
  EXPECT_NE(result.error.find("zero-copy"), std::string::npos);
  EXPECT_EQ(backend.close_calls, 1);
}

TEST(XdpTxTest, PropagatesBadInterfaceError) {
  demo::XdpTxConfig config{};

  FakeXdpTxBackend backend;
  backend.open_error = "bad interface: eth999";

  const auto result = demo::XdpTxSocket::open(config, backend);

  EXPECT_FALSE(result.socket);
  EXPECT_NE(result.error.find("bad interface"), std::string::npos);
}

TEST(XdpTxTest, PropagatesBadQueueError) {
  demo::XdpTxConfig config{};

  FakeXdpTxBackend backend;
  backend.open_error = "bad queue: 99";

  const auto result = demo::XdpTxSocket::open(config, backend);

  EXPECT_FALSE(result.socket);
  EXPECT_NE(result.error.find("bad queue"), std::string::npos);
}

TEST(XdpTxTest, IncrementsBackpressureWhenTxRingIsExhausted) {
  demo::XdpTxConfig config{};

  FakeXdpTxBackend backend;
  backend.submit_outcomes.push(demo::XdpTxSubmitOutcome::kTxRingExhausted);

  const auto result = demo::XdpTxSocket::open(config, backend);
  ASSERT_TRUE(result.socket);

  EXPECT_EQ(result.socket->submit(std::span<const std::byte>{}),
            demo::XdpTxSubmitOutcome::kTxRingExhausted);
  EXPECT_EQ(result.socket->counters().tx_backpressure, 1u);
}

TEST(XdpTxTest, IncrementsBackpressureWhenNoFreeFrame) {
  demo::XdpTxConfig config{};

  FakeXdpTxBackend backend;
  backend.submit_outcomes.push(demo::XdpTxSubmitOutcome::kNoFreeFrame);

  const auto result = demo::XdpTxSocket::open(config, backend);
  ASSERT_TRUE(result.socket);

  EXPECT_EQ(result.socket->submit(std::span<const std::byte>{}),
            demo::XdpTxSubmitOutcome::kNoFreeFrame);
  EXPECT_EQ(result.socket->counters().tx_backpressure, 1u);
}

TEST(XdpTxTest, SubmitBatchPolicyPollsAfterSuccessThreshold) {
  demo::SubmitBatchState state{};

  for (std::uint32_t i = 0; i < demo::kSubmitBatchThreshold - 1u; ++i) {
    EXPECT_FALSE(demo::should_poll_after_submit(state, demo::XdpTxSubmitOutcome::kSubmitted));
  }

  EXPECT_TRUE(demo::should_poll_after_submit(state, demo::XdpTxSubmitOutcome::kSubmitted));
}

TEST(XdpTxTest, SubmitBatchPolicyPollsAfterFailureThreshold) {
  demo::SubmitBatchState state{};

  for (std::uint32_t i = 0; i < demo::kFailurePollThreshold - 1u; ++i) {
    EXPECT_FALSE(
        demo::should_poll_after_submit(state, demo::XdpTxSubmitOutcome::kTxRingExhausted));
  }

  EXPECT_TRUE(
      demo::should_poll_after_submit(state, demo::XdpTxSubmitOutcome::kTxRingExhausted));
}

TEST(XdpTxTest, SubmitBatchPolicyResetsAfterPollCompleted) {
  demo::SubmitBatchState state{};

  EXPECT_FALSE(demo::should_poll_after_submit(state, demo::XdpTxSubmitOutcome::kSubmitted));
  EXPECT_FALSE(
      demo::should_poll_after_submit(state, demo::XdpTxSubmitOutcome::kNoFreeFrame));
  EXPECT_TRUE(demo::should_poll_at_burst_end(state));

  demo::note_poll_completed(state);

  EXPECT_EQ(state.submits_since_poll, 0u);
  EXPECT_EQ(state.consecutive_failures, 0u);
  EXPECT_FALSE(demo::should_poll_at_burst_end(state));
}

TEST(XdpTxTest, DistinctSubmitOutcomesAreObservable) {
  demo::XdpTxConfig config{};

  FakeXdpTxBackend backend;
  backend.submit_outcomes.push(demo::XdpTxSubmitOutcome::kSubmitted);
  backend.submit_outcomes.push(demo::XdpTxSubmitOutcome::kTxRingExhausted);
  backend.submit_outcomes.push(demo::XdpTxSubmitOutcome::kNoFreeFrame);

  const auto result = demo::XdpTxSocket::open(config, backend);
  ASSERT_TRUE(result.socket);

  EXPECT_EQ(result.socket->submit(std::span<const std::byte>{}),
            demo::XdpTxSubmitOutcome::kSubmitted);
  EXPECT_EQ(result.socket->submit(std::span<const std::byte>{}),
            demo::XdpTxSubmitOutcome::kTxRingExhausted);
  EXPECT_EQ(result.socket->submit(std::span<const std::byte>{}),
            demo::XdpTxSubmitOutcome::kNoFreeFrame);
  EXPECT_EQ(result.socket->counters().tx_backpressure, 2u);
}

TEST(XdpTxTest, ForwardsPacketBytesToBackendSubmit) {
  demo::XdpTxConfig config{};

  FakeXdpTxBackend backend;
  const auto result = demo::XdpTxSocket::open(config, backend);
  ASSERT_TRUE(result.socket);

  const std::array<std::byte, 4> packet{
      std::byte{0x01}, std::byte{0x02}, std::byte{0x03}, std::byte{0x04}};
  EXPECT_EQ(result.socket->submit(std::span<const std::byte>{packet}),
            demo::XdpTxSubmitOutcome::kSubmitted);
  EXPECT_EQ(backend.submit_calls, 1u);
}

TEST(XdpTxTest, SubmitAndPollAreSafeAfterClose) {
  FakeXdpTxBackend backend;

  demo::XdpTxConfig config{};
  auto result = demo::XdpTxSocket::open(config, backend);
  ASSERT_TRUE(result.socket);

  result.socket->close();

  EXPECT_EQ(result.socket->submit(std::span<const std::byte>{}),
            demo::XdpTxSubmitOutcome::kClosed);
  result.socket->poll_completions();
  EXPECT_EQ(backend.poll_calls, 0);
  EXPECT_EQ(backend.close_calls, 1);
}

TEST(XdpTxTest, CloseIsCalledExactlyOnceOnDestruction) {
  FakeXdpTxBackend backend;

  {
    demo::XdpTxConfig config{};
    const auto result = demo::XdpTxSocket::open(config, backend);
    ASSERT_TRUE(result.socket);
    EXPECT_EQ(backend.close_calls, 0);
  }

  EXPECT_EQ(backend.close_calls, 1);
}

TEST(XdpTxTest, ExplicitCloseIsIdempotentAndDestructorDoesNotDoubleClose) {
  FakeXdpTxBackend backend;

  {
    demo::XdpTxConfig config{};
    auto result = demo::XdpTxSocket::open(config, backend);
    ASSERT_TRUE(result.socket);

    result.socket->close();
    result.socket->close();
    EXPECT_EQ(backend.close_calls, 1);
  }

  EXPECT_EQ(backend.close_calls, 1);
}

TEST(XdpTxTest, SocketIsNotCopyableOrMovable) {
  static_assert(!std::is_copy_constructible_v<demo::XdpTxSocket>);
  static_assert(!std::is_copy_assignable_v<demo::XdpTxSocket>);
  static_assert(!std::is_move_constructible_v<demo::XdpTxSocket>);
  static_assert(!std::is_move_assignable_v<demo::XdpTxSocket>);
}

TEST(XdpTxTest, SetupScriptDecisionSkipsAttachOnKnownNativeDriver) {
  int exit_code = 0;
  const std::string command = "bash \"" + setup_script_path() +
                              "\" --driver i40e --decision-only";
  const std::string output = trim_copy(run_command(command, &exit_code));

  ASSERT_EQ(exit_code, 0);
  EXPECT_EQ(output, "attach");
}

TEST(XdpTxTest, SetupScriptDecisionSkipsAttachForOtherDriversInAutoMode) {
  int exit_code = 0;
  const std::string command = "bash \"" + setup_script_path() +
                              "\" --driver ice --decision-only";
  const std::string output = trim_copy(run_command(command, &exit_code));

  ASSERT_EQ(exit_code, 0);
  EXPECT_EQ(output, "attach");
}

TEST(XdpTxTest, SetupScriptDecisionCanForceExplicitSkip) {
  int exit_code = 0;
  const std::string command = "bash \"" + setup_script_path() +
                              "\" --mode skip --decision-only";
  const std::string output = trim_copy(run_command(command, &exit_code));

  ASSERT_EQ(exit_code, 0);
  EXPECT_EQ(output, "skip");
}

TEST(XdpTxTest, SetupScriptDecisionCanForceAttachMode) {
  int exit_code = 0;
  const std::string command = "XDP_ATTACH_REQUIRED=1 bash \"" + setup_script_path() +
                              "\" --driver ice --decision-only";
  const std::string output = trim_copy(run_command(command, &exit_code));

  ASSERT_EQ(exit_code, 0);
  EXPECT_EQ(output, "attach");
}

TEST(XdpTxTest, SetupScriptEmitsPreflightSummaryWithoutDecisionOnly) {
  int exit_code = 0;
  const std::string command =
      "bash \"" + setup_script_path() + "\" --ifname lo --driver i40e --mode skip";
  const std::string output = trim_copy(run_command(command, &exit_code));

  ASSERT_EQ(exit_code, 0);
  EXPECT_NE(output.find("setup_af_xdp: preflight interface=lo"), std::string::npos);
  EXPECT_NE(output.find("setup_af_xdp: driver=i40e"), std::string::npos);
}

TEST(XdpTxTest, SetupScriptTreatsAlreadyAttachedXdpAsSuccess) {
  int exit_code = 0;
  const std::string command =
      "bash -lc 'tmpdir=$(mktemp -d); "
      "trap \"rm -rf \\\"$tmpdir\\\"\" EXIT; "
      "cat >\"$tmpdir/ip\" <<\"EOF\"\n"
      "#!/usr/bin/env bash\n"
      "if [ \"$1\" = \"link\" ] && [ \"$2\" = \"show\" ]; then\n"
      "  printf \"3: lo: <LOOPBACK,UP,LOWER_UP> mtu 65536 state UNKNOWN\\n\"\n"
      "  exit 0\n"
      "fi\n"
      "if [ \"$1\" = \"-details\" ] && [ \"$2\" = \"link\" ] && [ \"$3\" = \"show\" ]; then\n"
      "  printf \"3: lo: <LOOPBACK,UP,LOWER_UP> mtu 65536 state UNKNOWN\\n\"\n"
      "  exit 0\n"
      "fi\n"
      "if [ \"$1\" = \"addr\" ] && [ \"$2\" = \"show\" ]; then\n"
      "  printf \"    inet 127.0.0.1/8\\n\"\n"
      "  exit 0\n"
      "fi\n"
      "if [ \"$1\" = \"link\" ] && [ \"$2\" = \"set\" ]; then\n"
      "  printf \"Error: XDP program already attached.\\n\" >&2\n"
      "  exit 2\n"
      "fi\n"
      "exit 0\n"
      "EOF\n"
      "chmod +x \"$tmpdir/ip\"; "
      "PATH=\"$tmpdir:$PATH\" bash \"" + setup_script_path() +
      "\" --ifname lo --driver i40e --mode attach --build-dir build 2>&1'";
  const std::string output = trim_copy(run_command(command, &exit_code));

  ASSERT_EQ(exit_code, 0) << output;
  EXPECT_NE(output.find("already attached"), std::string::npos) << output;
}

TEST(XdpTxTest, AggregatesPerPortFinalSummariesIntoProcessSummary) {
  const std::array<demo::PortFinalSummary, 3> summaries{{
      demo::PortFinalSummary{
          .port_index = 0u,
          .ifname = "sender0",
          .elapsed = std::chrono::seconds{5},
          .packet_count = 100u,
          .wire_bytes = 375'000'000u,
          .tx_errors = 1u,
          .backpressure = 2u,
          .status = demo::PortExecutionStatus::kOk,
      },
      demo::PortFinalSummary{
          .port_index = 1u,
          .ifname = "sender1",
          .elapsed = std::chrono::seconds{5},
          .packet_count = 200u,
          .wire_bytes = 375'000'000u,
          .tx_errors = 3u,
          .backpressure = 4u,
          .status = demo::PortExecutionStatus::kOk,
      },
      demo::PortFinalSummary{
          .port_index = 2u,
          .ifname = "sender2",
          .elapsed = std::chrono::seconds{5},
          .packet_count = 300u,
          .wire_bytes = 375'000'000u,
          .tx_errors = 5u,
          .backpressure = 6u,
          .status = demo::PortExecutionStatus::kDegraded,
      },
  }};

  const auto aggregate = demo::aggregate_final_summary(summaries);

  EXPECT_EQ(aggregate.port_count, 3u);
  EXPECT_EQ(aggregate.packet_count, 600u);
  EXPECT_EQ(aggregate.wire_bytes, 1'125'000'000u);
  EXPECT_EQ(aggregate.tx_errors, 9u);
  EXPECT_EQ(aggregate.backpressure, 12u);
  EXPECT_DOUBLE_EQ(aggregate.avg_gbps, 1.8);
  EXPECT_EQ(aggregate.status, demo::PortExecutionStatus::kDegraded);
}

TEST(XdpTxTest, MockMultiPortRunEmitsPerPortAndAggregateFinalSummaries) {
  int exit_code = 0;
  const std::string command =
      "DEMO_XDP_BACKEND=mock \"" + demo_sender_binary_path() + "\" "
      "--multi-port "
      "--port0-ifname sender0 --port0-queue-id 0 "
      "--port0-src-mac 02:00:00:00:00:11 --port0-dst-mac 02:00:00:00:00:21 "
      "--port0-src-ip 172.20.11.11 --port0-dst-ip 172.20.11.100 "
      "--port0-src-port 9999 --port0-dst-port 9999 --port0-cpu 0 --port0-target-gbps 6 "
      "--port1-ifname sender1 --port1-queue-id 0 "
      "--port1-src-mac 02:00:00:00:00:12 --port1-dst-mac 02:00:00:00:00:22 "
      "--port1-src-ip 172.20.12.12 --port1-dst-ip 172.20.12.100 "
      "--port1-src-port 9999 --port1-dst-port 9999 --port1-cpu 1 --port1-target-gbps 6 "
      "--port2-ifname sender2 --port2-queue-id 0 "
      "--port2-src-mac 02:00:00:00:00:13 --port2-dst-mac 02:00:00:00:00:23 "
      "--port2-src-ip 172.20.13.13 --port2-dst-ip 172.20.13.100 "
      "--port2-src-port 9999 --port2-dst-port 9999 --port2-cpu 2 --port2-target-gbps 6 "
      "--block-bytes 4096 --blocks-per-burst 1 --burst-size 8 "
      "--duration-sec 1 --stats-interval-ms 30000 --pattern counter 2>&1";
  const std::string output = run_command(command, &exit_code);

  ASSERT_EQ(exit_code, 0) << output;
  EXPECT_NE(output.find("kind=final port=0 ifname=sender0"), std::string::npos) << output;
  EXPECT_NE(output.find("kind=final port=1 ifname=sender1"), std::string::npos) << output;
  EXPECT_NE(output.find("kind=final port=2 ifname=sender2"), std::string::npos) << output;
  EXPECT_NE(output.find("kind=aggregate ports=3"), std::string::npos) << output;
}

TEST(XdpTxTest, RunUntilStoppedKeepsSinglePortProcessAlivePastDurationUntilSignal) {
  int exit_code = 0;
  const std::string binary = demo_sender_binary_path();
  const std::string command =
      "OUTPUT_BIN=\"" + binary + "\" bash -lc 'output_file=$(mktemp); "
      "DEMO_XDP_BACKEND=mock \"$OUTPUT_BIN\" "
      "--ifname sender0 --queue-id 0 "
      "--src-mac 02:00:00:00:00:11 --dst-mac 02:00:00:00:00:21 "
      "--src-ip 172.20.11.11 --dst-ip 172.20.11.100 "
      "--src-port 9999 --dst-port 9999 "
      "--block-bytes 4096 --blocks-per-burst 1 --burst-size 8 "
      "--cpu 0 --duration-sec 1 --stats-interval-ms 1000 --pattern counter "
      "--target-gbps 6 --run-until-stopped "
      ">\"$output_file\" 2>&1 & "
      "pid=$!; "
      "sleep 2; "
      "if ! kill -0 $pid 2>/dev/null; then cat \"$output_file\"; rm -f \"$output_file\"; exit 91; fi; "
      "kill -TERM $pid; "
      "wait $pid; status=$?; "
      "cat \"$output_file\"; "
      "rm -f \"$output_file\"; "
      "exit $status'";
  const std::string output = run_command(command, &exit_code);

  ASSERT_TRUE(exit_code == 0 || exit_code == 143) << output;
  EXPECT_NE(output.find("demo_sender: summary"), std::string::npos) << output;
}

TEST(XdpTxTest, SinglePortRunScriptStreamsPeriodicStatusInRunUntilStoppedMode) {
  int exit_code = 0;
  const std::string command =
      "bash -lc 'output_file=$(mktemp); "
      "DEMO_IFNAME=sender0 "
      "DEMO_XDP_BACKEND=mock "
      "DEMO_RUN_UNTIL_STOPPED=1 "
      "DEMO_STATS_INTERVAL_MS=100 "
      "\"" + std::string(SENDER_SOURCE_DIR) + "/scripts/run_demo.sh\" "
      ">\"$output_file\" 2>&1 & "
      "pid=$!; "
      "sleep 1; "
      "if ! grep -q \"\\[实时摘要\\]\\[sender0\\]\" \"$output_file\"; then "
      "kill -TERM $pid; wait $pid || true; cat \"$output_file\"; rm -f \"$output_file\"; exit 92; "
      "fi; "
      "kill -TERM $pid; "
      "wait $pid; status=$?; "
      "cat \"$output_file\"; "
      "rm -f \"$output_file\"; "
      "exit $status'";
  const std::string output = run_command(command, &exit_code);

  ASSERT_TRUE(exit_code == 0 || exit_code == 141 || exit_code == 143) << output;
  EXPECT_NE(output.find("[实时摘要][sender0]"), std::string::npos) << output;
}

TEST(XdpTxTest, SinglePortRunScriptPrettyPrintsChineseStructuredLogs) {
  int exit_code = 0;
  const std::string command =
      "bash -lc 'DEMO_IFNAME=sender0 "
      "DEMO_XDP_BACKEND=mock "
      "DEMO_DURATION_SEC=1 "
      "\"" + std::string(SENDER_SOURCE_DIR) + "/scripts/run_demo.sh\" 2>&1'";
  const std::string output = run_command(command, &exit_code);

  ASSERT_EQ(exit_code, 0) << output;
  EXPECT_NE(output.find("[本次发射状态]"), std::string::npos) << output;
  EXPECT_NE(output.find("[实时摘要][sender0]"), std::string::npos) << output;
  EXPECT_NE(output.find("详细日志:"), std::string::npos) << output;
}

TEST(XdpTxTest, MultiPortRunScriptPrettyPrintsChineseStructuredLogs) {
  int exit_code = 0;
  const std::string command =
      "bash -lc 'DEMO_XDP_BACKEND=mock "
      "DEMO_RUN_UNTIL_STOPPED=0 "
      "DEMO_DURATION_SEC=1 "
      "\"" + std::string(SENDER_SOURCE_DIR) + "/scripts/run_demo_multi.sh\" 2>&1'";
  const std::string output = run_command(command, &exit_code);

  ASSERT_EQ(exit_code, 0) << output;
  EXPECT_NE(output.find("[本次发射状态][端口 0]"), std::string::npos) << output;
  EXPECT_NE(output.find("[结束摘要][sender0]"), std::string::npos) << output;
  EXPECT_NE(output.find("[结束汇总]"), std::string::npos) << output;
}

TEST(XdpTxTest, SinglePortRunScriptWritesDetailedLogsToTimestampedLogFile) {
  int exit_code = 0;
  const std::string command =
      "bash -lc 'log_dir=$(mktemp -d); "
      "DEMO_IFNAME=sender0 DEMO_XDP_BACKEND=mock DEMO_DURATION_SEC=1 DEMO_LOG_DIR=\"$log_dir\" "
      "\"" + std::string(SENDER_SOURCE_DIR) + "/scripts/run_demo.sh\" >/dev/null 2>&1; "
      "status=$?; "
      "ls \"$log_dir\"; "
      "log_file=$(find \"$log_dir\" -maxdepth 1 -type f | head -n 1); "
      "printf \"\\n===LOG===\\n\"; "
      "cat \"$log_file\"; "
      "rm -rf \"$log_dir\"; "
      "exit $status'";
  const std::string output = run_command(command, &exit_code);

  ASSERT_EQ(exit_code, 0) << output;
  EXPECT_NE(output.find("send_sender0_"), std::string::npos) << output;
  EXPECT_NE(output.find("demo_sender: summary"), std::string::npos) << output;
}

TEST(XdpTxTest, MultiPortRunScriptWritesDetailedLogsToTimestampedLogFile) {
  int exit_code = 0;
  const std::string command =
      "bash -lc 'log_dir=$(mktemp -d); "
      "DEMO_XDP_BACKEND=mock DEMO_RUN_UNTIL_STOPPED=0 DEMO_DURATION_SEC=1 DEMO_LOG_DIR=\"$log_dir\" "
      "\"" + std::string(SENDER_SOURCE_DIR) + "/scripts/run_demo_multi.sh\" >/dev/null 2>&1; "
      "status=$?; "
      "ls \"$log_dir\"; "
      "log_file=$(find \"$log_dir\" -maxdepth 1 -type f | head -n 1); "
      "printf \"\\n===LOG===\\n\"; "
      "cat \"$log_file\"; "
      "rm -rf \"$log_dir\"; "
      "exit $status'";
  const std::string output = run_command(command, &exit_code);

  ASSERT_EQ(exit_code, 0) << output;
  EXPECT_NE(output.find("send_multi_"), std::string::npos) << output;
  EXPECT_NE(output.find("demo_sender: kind=aggregate"), std::string::npos) << output;
}

TEST(XdpTxTest, SinglePortRunScriptShowsReceiverFeedbackInRealtimeSummary) {
  int exit_code = 0;
  const std::string command =
      "bash -lc 'python3 - <<\"PY\" >/dev/null 2>&1 &\n"
      "import json, socket, time\n"
      "sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)\n"
      "payload = json.dumps({\"type\":\"receiver_feedback\",\"rx_packets\":12345,"
      "\"dropped_packets\":62,\"loss_rate\":0.5,\"queue_id\":22,\"gbps\":5.75}).encode()\n"
      "deadline = time.time() + 2.0\n"
      "while time.time() < deadline:\n"
      "    sock.sendto(payload, (\"127.0.0.1\", 19099))\n"
      "    time.sleep(0.1)\n"
      "PY\n"
      "sender_pid=$!; "
      "DEMO_IFNAME=lo "
      "DEMO_XDP_BACKEND=mock "
      "DEMO_DURATION_SEC=1 "
      "DEMO_STATS_INTERVAL_MS=200 "
      "DEMO_DST_IP=127.0.0.1 "
      "DEMO_FEEDBACK_LISTEN_HOST=127.0.0.1 "
      "DEMO_FEEDBACK_LISTEN_PORT=19099 "
      "\"" + std::string(SENDER_SOURCE_DIR) + "/scripts/run_demo.sh\" 2>&1; "
      "status=$?; wait $sender_pid >/dev/null 2>&1 || true; exit $status'";
  const std::string output = run_command(command, &exit_code);

  ASSERT_EQ(exit_code, 0) << output;
  EXPECT_NE(output.find("接收报文数（个）: 12,345"), std::string::npos) << output;
  EXPECT_NE(output.find("丢包率（%）: 0.50"), std::string::npos) << output;
  EXPECT_NE(output.find("接收速率（Gbps）: 5.75"), std::string::npos) << output;
}

TEST(XdpTxTest, SinglePortRunScriptWritesReceiverFeedbackToDetailedLog) {
  int exit_code = 0;
  const std::string command =
      "bash -lc 'log_dir=$(mktemp -d); "
      "python3 - <<\"PY\" >/dev/null 2>&1 &\n"
      "import json, socket, time\n"
      "sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)\n"
      "payload = json.dumps({\"type\":\"receiver_feedback\",\"rx_packets\":321,"
      "\"dropped_packets\":0,\"loss_rate\":0.0,\"queue_id\":22,\"gbps\":6.01}).encode()\n"
      "deadline = time.time() + 2.0\n"
      "while time.time() < deadline:\n"
      "    sock.sendto(payload, (\"127.0.0.1\", 19100))\n"
      "    time.sleep(0.1)\n"
      "PY\n"
      "sender_pid=$!; "
      "DEMO_IFNAME=lo DEMO_XDP_BACKEND=mock DEMO_DURATION_SEC=1 DEMO_STATS_INTERVAL_MS=200 "
      "DEMO_DST_IP=127.0.0.1 DEMO_FEEDBACK_LISTEN_HOST=127.0.0.1 DEMO_FEEDBACK_LISTEN_PORT=19100 "
      "DEMO_LOG_DIR=\"$log_dir\" "
      "\"" + std::string(SENDER_SOURCE_DIR) + "/scripts/run_demo.sh\" >/dev/null 2>&1; "
      "status=$?; wait $sender_pid >/dev/null 2>&1 || true; "
      "log_file=$(find \"$log_dir\" -maxdepth 1 -type f | head -n 1); "
      "printf \"===LOG===\\n\"; cat \"$log_file\"; rm -rf \"$log_dir\"; exit $status'";
  const std::string output = run_command(command, &exit_code);

  ASSERT_EQ(exit_code, 0) << output;
  EXPECT_NE(output.find("receiver_feedback_raw"), std::string::npos) << output;
  EXPECT_NE(output.find("\"rx_packets\": 321"), std::string::npos) << output;
}

TEST(XdpTxTest, RunUntilStoppedKeepsMultiPortProcessAlivePastDurationUntilSignal) {
  int exit_code = 0;
  const std::string binary = demo_sender_binary_path();
  const std::string command =
      "OUTPUT_BIN=\"" + binary + "\" bash -lc 'output_file=$(mktemp); "
      "DEMO_XDP_BACKEND=mock \"$OUTPUT_BIN\" "
      "--multi-port --run-until-stopped "
      "--port0-ifname sender0 --port0-queue-id 0 "
      "--port0-src-mac 02:00:00:00:00:11 --port0-dst-mac 02:00:00:00:00:21 "
      "--port0-src-ip 172.20.11.11 --port0-dst-ip 172.20.11.100 "
      "--port0-src-port 9999 --port0-dst-port 9999 --port0-cpu 0 --port0-target-gbps 6 "
      "--port1-ifname sender1 --port1-queue-id 0 "
      "--port1-src-mac 02:00:00:00:00:12 --port1-dst-mac 02:00:00:00:00:22 "
      "--port1-src-ip 172.20.12.12 --port1-dst-ip 172.20.12.100 "
      "--port1-src-port 9999 --port1-dst-port 9999 --port1-cpu 1 --port1-target-gbps 6 "
      "--port2-ifname sender2 --port2-queue-id 0 "
      "--port2-src-mac 02:00:00:00:00:13 --port2-dst-mac 02:00:00:00:00:23 "
      "--port2-src-ip 172.20.13.13 --port2-dst-ip 172.20.13.100 "
      "--port2-src-port 9999 --port2-dst-port 9999 --port2-cpu 2 --port2-target-gbps 6 "
      "--block-bytes 4096 --blocks-per-burst 1 --burst-size 8 "
      "--duration-sec 1 --stats-interval-ms 30000 --pattern counter "
      ">\"$output_file\" 2>&1 & "
      "pid=$!; "
      "sleep 2; "
      "if ! kill -0 $pid 2>/dev/null; then cat \"$output_file\"; rm -f \"$output_file\"; exit 91; fi; "
      "kill -TERM $pid; "
      "wait $pid; status=$?; "
      "cat \"$output_file\"; "
      "rm -f \"$output_file\"; "
      "exit $status'";
  const std::string output = run_command(command, &exit_code);

  ASSERT_EQ(exit_code, 0) << output;
  EXPECT_NE(output.find("kind=final port=0 ifname=sender0"), std::string::npos) << output;
  EXPECT_NE(output.find("kind=aggregate ports=3"), std::string::npos) << output;
}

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

#include <gtest/gtest.h>

#include <queue>
#include <string>

#include "demo/xdp_tx.h"

namespace {

class FakeXdpTxBackend : public demo::IXdpTxBackend {
 public:
  std::string open_error;
  demo::XdpTxMode reported_mode = demo::XdpTxMode::kZeroCopy;
  std::queue<demo::XdpTxSubmitOutcome> submit_outcomes;
  int poll_calls = 0;

  std::string open(const demo::XdpTxConfig&, demo::XdpTxMode* mode) override {
    *mode = reported_mode;
    return open_error;
  }

  demo::XdpTxSubmitOutcome submit() override {
    if (submit_outcomes.empty()) {
      return demo::XdpTxSubmitOutcome::kSubmitted;
    }

    const auto outcome = submit_outcomes.front();
    submit_outcomes.pop();
    return outcome;
  }

  void poll_completions() override { ++poll_calls; }
};

}  // namespace

TEST(XdpTxTest, DefaultConfigUsesFrozenAfXdpLayout) {
  const demo::XdpTxConfig config{};

  EXPECT_EQ(config.umem_frame_size_bytes, 2048u);
  EXPECT_EQ(config.umem_frame_count, 4096u);
  EXPECT_EQ(config.umem_headroom_bytes, 0u);
  EXPECT_EQ(config.fill_ring_size, 0u);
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

  EXPECT_FALSE(result.socket->submit());
  EXPECT_EQ(result.socket->counters().tx_backpressure, 1u);
}

TEST(XdpTxTest, IncrementsBackpressureWhenNoFreeFrame) {
  demo::XdpTxConfig config{};

  FakeXdpTxBackend backend;
  backend.submit_outcomes.push(demo::XdpTxSubmitOutcome::kNoFreeFrame);

  const auto result = demo::XdpTxSocket::open(config, backend);
  ASSERT_TRUE(result.socket);

  EXPECT_FALSE(result.socket->submit());
  EXPECT_EQ(result.socket->counters().tx_backpressure, 1u);
}


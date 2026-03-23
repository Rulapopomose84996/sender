#include <gtest/gtest.h>
#include <stdexcept>

#include "demo/cli.h"
#include "demo/protocol.h"
#include "demo/stats.h"

TEST(ProtocolTest, BlockSizeMustBeMultipleOfFour) {
  EXPECT_TRUE(demo::is_block_size_multiple_of_four(4096u));
  EXPECT_FALSE(demo::is_block_size_multiple_of_four(4098u));
  EXPECT_THROW(static_cast<void>(demo::plan_fragments(4098u)), std::invalid_argument);
}

TEST(ProtocolTest, MaximumFragmentPayloadIs1440) {
  EXPECT_EQ(demo::kMaximumFragmentPayloadBytes, 1440u);
}

TEST(ProtocolTest, FragmentCountForSmallBlocks) {
  const auto plan = demo::plan_fragments(4u);
  EXPECT_EQ(plan.fragment_count, 1u);
  EXPECT_EQ(plan.tail_fragment_bytes, 4u);
}

TEST(ProtocolTest, FragmentCountForLargeBlocks) {
  const auto plan = demo::plan_fragments(2880u);
  EXPECT_EQ(plan.fragment_count, 2u);
  EXPECT_EQ(plan.tail_fragment_bytes, 1440u);
}

TEST(ProtocolTest, TailFragmentLengthUsesRemainderBytes) {
  const auto plan = demo::plan_fragments(1444u);
  EXPECT_EQ(plan.fragment_count, 2u);
  EXPECT_EQ(plan.tail_fragment_bytes, 4u);
}

TEST(ProtocolTest, FixedHeaderConstantsAreStable) {
  EXPECT_EQ(demo::kDemoHeaderMagic, 0x58445054u);
  EXPECT_EQ(demo::kDemoHeaderVersion, 0x0001u);
  EXPECT_EQ(demo::kDemoHeaderFirstFragmentFlag, 0x0001u);
  EXPECT_EQ(demo::kDemoHeaderLastFragmentFlag, 0x0002u);
  EXPECT_EQ(demo::kDemoHeaderReserved, 0x0000u);
}

TEST(ProtocolTest, FirstAndLastFragmentFlagsAreSetCorrectly) {
  EXPECT_EQ(demo::fragment_flags(0u, 1u), 0x0003u);
  EXPECT_EQ(demo::fragment_flags(0u, 3u), 0x0001u);
  EXPECT_EQ(demo::fragment_flags(1u, 3u), 0x0000u);
  EXPECT_EQ(demo::fragment_flags(2u, 3u), 0x0002u);
}

TEST(ProtocolTest, FragmentFlagsRejectOutOfRangeFragmentIndex) {
  EXPECT_THROW(static_cast<void>(demo::fragment_flags(3u, 3u)), std::out_of_range);
}

TEST(ProtocolTest, BestEffortModeProducesNoSleepTarget) {
  const demo::RuntimeOptions options{};
  const demo::BurstAccounting burst{};

  EXPECT_TRUE(demo::is_best_effort_mode(options));
  EXPECT_EQ(demo::target_interval_for_burst(options, burst), std::chrono::nanoseconds{0});
}

TEST(ProtocolTest, TargetPpsBurstIntervalCalculation) {
  demo::RuntimeOptions options{};
  options.target_pps = 1'000'000ull;

  demo::BurstAccounting burst{};
  burst.packet_count = 32u;

  EXPECT_EQ(demo::target_interval_for_burst(options, burst), std::chrono::nanoseconds{32'000});
}

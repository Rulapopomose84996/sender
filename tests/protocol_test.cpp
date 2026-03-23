#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

#include "demo/cli.h"
#include "demo/iq_generator.h"
#include "demo/packet_builder.h"
#include "demo/protocol.h"
#include "demo/stats.h"
#include "reassembly_fixture.h"

namespace {

constexpr std::size_t kReassemblyBlockBytes = 2884u;
constexpr std::size_t kDemoHeaderOffset = demo::kEthernetHeaderSizeBytes +
                                          demo::kIpv4HeaderSizeBytes +
                                          demo::kUdpHeaderSizeBytes;
constexpr std::size_t kDemoHeaderBlockBytesOffset = kDemoHeaderOffset + 20u;
constexpr std::size_t kDemoHeaderFragPayloadBytesOffset = kDemoHeaderOffset + 28u;

demo::LinkConfig MakeLinkConfig() {
  return demo::LinkConfig{
      .src_mac = {0x02u, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u},
      .dst_mac = {0x02u, 0x00u, 0x00u, 0x00u, 0x00u, 0x02u},
      .src_ip = {192u, 0u, 2u, 1u},
      .dst_ip = {198u, 51u, 100u, 2u},
      .src_port = 4000u,
      .dst_port = 5000u,
  };
}

std::vector<demo::SerializedPacket> BuildPacketsForBlock(
    const std::vector<std::byte>& block) {
  const auto fragment_plan = demo::plan_fragments(
      static_cast<std::uint32_t>(block.size()));
  std::vector<demo::SerializedPacket> packets;
  packets.reserve(fragment_plan.fragment_count);

  for (std::uint32_t frag_idx = 0; frag_idx < fragment_plan.fragment_count;
       ++frag_idx) {
    const bool is_tail_fragment =
        (frag_idx + 1u) == fragment_plan.fragment_count;
    const std::size_t frag_payload_bytes =
        is_tail_fragment ? static_cast<std::size_t>(fragment_plan.tail_fragment_bytes)
                         : demo::kMaximumFragmentPayloadBytes;
    const std::size_t frag_offset =
        static_cast<std::size_t>(frag_idx) * demo::kMaximumFragmentPayloadBytes;

    const demo::DemoHeader header{
        .magic = demo::kDemoHeaderMagic,
        .version = demo::kDemoHeaderVersion,
        .flags = demo::fragment_flags(frag_idx, fragment_plan.fragment_count),
        .stream_id = 0u,
        .block_id = 0x0102030405060708ull,
        .block_bytes = static_cast<std::uint32_t>(block.size()),
        .frag_idx = static_cast<std::uint16_t>(frag_idx),
        .frag_count = static_cast<std::uint16_t>(fragment_plan.fragment_count),
        .frag_payload_bytes = static_cast<std::uint16_t>(frag_payload_bytes),
        .reserved = demo::kDemoHeaderReserved,
    };

    const auto payload = std::span<const std::byte>{
        block.data() + frag_offset, frag_payload_bytes};
    packets.push_back(demo::build_packet(MakeLinkConfig(), header, payload));
  }

  return packets;
}

void WriteU16Le(std::vector<std::byte>& bytes, std::size_t offset, std::uint16_t value) {
  bytes[offset] = static_cast<std::byte>(value & 0xffu);
  bytes[offset + 1] = static_cast<std::byte>((value >> 8u) & 0xffu);
}

void WriteU32Le(std::vector<std::byte>& bytes, std::size_t offset, std::uint32_t value) {
  bytes[offset] = static_cast<std::byte>(value & 0xffu);
  bytes[offset + 1] = static_cast<std::byte>((value >> 8u) & 0xffu);
  bytes[offset + 2] = static_cast<std::byte>((value >> 16u) & 0xffu);
  bytes[offset + 3] = static_cast<std::byte>((value >> 24u) & 0xffu);
}

demo::SerializedPacket TamperFragmentSizingAndBlockBytes(
    const demo::SerializedPacket& packet,
    std::uint32_t block_bytes,
    std::uint16_t frag_payload_bytes) {
  auto tampered = packet;
  WriteU32Le(tampered.bytes, kDemoHeaderBlockBytesOffset, block_bytes);
  WriteU16Le(tampered.bytes, kDemoHeaderFragPayloadBytesOffset, frag_payload_bytes);
  tampered.bytes.resize(kDemoHeaderOffset + demo::kDemoHeaderSizeBytes + frag_payload_bytes);
  return tampered;
}

}  // namespace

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

TEST(ProtocolTest, BurstAccountingObserveFragmentPayloadBytes) {
  demo::BurstAccounting burst{};

  burst.observe_fragment_payload_bytes(4u);

  EXPECT_EQ(burst.packet_count, 1u);
  EXPECT_EQ(burst.wire_bytes, demo::kFragmentWireBytesOverhead + 4u);
}

TEST(ProtocolTest, StatsCollectorAccumulatesBurstAndTxErrors) {
  demo::BurstAccounting first_burst{};
  first_burst.observe_fragment_payload_bytes(1440u);
  first_burst.observe_fragment_payload_bytes(320u);

  demo::BurstAccounting second_burst{};
  second_burst.observe_fragment_payload_bytes(4u);

  demo::StatsCollector stats{};
  stats.record_burst(first_burst);
  stats.record_tx_error();
  stats.record_burst(second_burst);

  EXPECT_EQ(stats.burst_count(), 2u);
  EXPECT_EQ(stats.packet_count(), 3u);
  EXPECT_EQ(stats.wire_bytes(), first_burst.wire_bytes + second_burst.wire_bytes);
  EXPECT_EQ(stats.tx_errors(), 1u);
}

TEST(ProtocolTest, TargetGbpsBurstIntervalClampsToNanosecondsMax) {
  demo::RuntimeOptions options{};
  options.target_gbps = std::numeric_limits<double>::min();

  demo::BurstAccounting burst{};
  burst.packet_count = 1u;
  burst.wire_bytes = std::numeric_limits<std::uint64_t>::max();

  EXPECT_EQ(demo::target_interval_for_burst(options, burst),
            std::chrono::nanoseconds::max());
}

TEST(ProtocolTest, ReassemblesAllFragmentsIntoOriginalBlock) {
  const auto block = demo::generate_iq_block(kReassemblyBlockBytes);
  const auto packets = BuildPacketsForBlock(block);
  demo::test_support::FragmentReassemblyFixture reassembler{};

  for (const auto& packet : packets) {
    EXPECT_TRUE(reassembler.append_packet(packet));
  }

  const auto assembled = reassembler.finish();
  ASSERT_TRUE(assembled.has_value());
  EXPECT_EQ(*assembled, block);
}

TEST(ProtocolTest, MissingFragmentProducesIncompleteResult) {
  const auto block = demo::generate_iq_block(kReassemblyBlockBytes);
  const auto packets = BuildPacketsForBlock(block);
  demo::test_support::FragmentReassemblyFixture reassembler{};

  for (std::size_t i = 0; i < packets.size(); ++i) {
    if (i == 1u) {
      continue;
    }
    EXPECT_TRUE(reassembler.append_packet(packets[i]));
  }

  EXPECT_FALSE(reassembler.finish().has_value());
}

TEST(ProtocolTest, DuplicateFragmentIsRejected) {
  const auto block = demo::generate_iq_block(kReassemblyBlockBytes);
  const auto packets = BuildPacketsForBlock(block);
  demo::test_support::FragmentReassemblyFixture reassembler{};

  ASSERT_FALSE(packets.empty());
  EXPECT_TRUE(reassembler.append_packet(packets.front()));
  EXPECT_FALSE(reassembler.append_packet(packets.front()));
}

TEST(ProtocolTest, TamperedFragmentSizingAndBlockBytesAreRejected) {
  const auto block = demo::generate_iq_block(kReassemblyBlockBytes);
  const auto packets = BuildPacketsForBlock(block);
  ASSERT_GE(packets.size(), 2u);

  const auto malformed = TamperFragmentSizingAndBlockBytes(
      packets.front(), static_cast<std::uint32_t>(kReassemblyBlockBytes - 4u), 1436u);

  demo::test_support::FragmentReassemblyFixture reassembler{};
  EXPECT_FALSE(reassembler.append_packet(malformed));
}

TEST(ProtocolTest, OutOfOrderArrivalStillReassemblesTheOriginalBlock) {
  const auto block = demo::generate_iq_block(kReassemblyBlockBytes);
  auto packets = BuildPacketsForBlock(block);
  std::reverse(packets.begin(), packets.end());

  demo::test_support::FragmentReassemblyFixture reassembler{};
  for (const auto& packet : packets) {
    EXPECT_TRUE(reassembler.append_packet(packet));
  }

  const auto assembled = reassembler.finish();
  ASSERT_TRUE(assembled.has_value());
  EXPECT_EQ(*assembled, block);
}

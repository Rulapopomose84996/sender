#include <array>
#include <cstdint>
#include <span>

#include <gtest/gtest.h>

#include "protocol/data_packet_builder.h"

namespace {

using radar_sender::protocol::CommonHeaderV31;
using radar_sender::protocol::DataPacketBuilder;
using radar_sender::protocol::DataPacketInput;
using radar_sender::protocol::DataSpecificHeaderV10;
using radar_sender::protocol::ExecutionSnapshotV10;

TEST(DataPacketBuilderTest, BuildsSingleFragmentPacketWithSnapshotAndPadding) {
  CommonHeaderV31 common{};
  common.sequence_number = 10u;
  common.timestamp_ms = 0x0102030405060708ULL;
  common.packet_type = 0x03u;
  common.protocol_version = 0x31u;
  common.source_id = 0x11u;
  common.dest_id = 0x01u;
  common.control_epoch = 1u;

  DataSpecificHeaderV10 specific{};
  specific.frame_counter = 1u;
  specific.cpi_count = 2u;
  specific.pulse_index = 3u;
  specific.sample_offset = 0u;
  specific.sample_count = 4u;
  specific.data_timestamp_ms = common.timestamp_ms;
  specific.health_summary = 0u;
  specific.beam_id = 5u;
  specific.frag_index = 0u;
  specific.total_frags = 1u;
  specific.tail_frag_payload_bytes = 6u;

  ExecutionSnapshotV10 snapshot{};
  snapshot.accumulation_count = 1u;

  constexpr std::array<std::uint8_t, 6> raw_payload{1u, 2u, 3u, 4u, 5u, 6u};
  std::array<std::uint8_t, 128> output{};

  DataPacketInput input{
      .common_header = common,
      .specific_header = specific,
      .snapshot = snapshot,
      .raw_payload = std::span<const std::uint8_t>(raw_payload),
  };

  const auto result = DataPacketBuilder::build(input, output);

  ASSERT_TRUE(result.status.ok()) << result.status.message();
  EXPECT_EQ(result.bytes_written, 32u + 40u + 40u + 8u);
  EXPECT_EQ(result.payload_len, 40u + 40u + 8u);
  EXPECT_EQ(output[16], static_cast<std::uint8_t>(result.payload_len & 0xFFu));
  EXPECT_EQ(output[17], static_cast<std::uint8_t>((result.payload_len >> 8u) & 0xFFu));
  EXPECT_EQ(output[32 + 34], 0x00u);
  EXPECT_EQ(output[32 + 36], 0x01u);
  EXPECT_EQ(output[32 + 38], 0x06u);
  EXPECT_EQ(output[32 + 39], 0x00u);
  EXPECT_EQ(output[32 + 40 + 40 + 0], 1u);
  EXPECT_EQ(output[32 + 40 + 40 + 5], 6u);
  EXPECT_EQ(output[32 + 40 + 40 + 6], 0u);
  EXPECT_EQ(output[32 + 40 + 40 + 7], 0u);
}

TEST(DataPacketBuilderTest, RejectsOutputBufferThatIsTooSmall) {
  std::array<std::uint8_t, 4> raw_payload{1u, 2u, 3u, 4u};
  std::array<std::uint8_t, 64> output{};

  DataPacketInput input{
      .raw_payload = std::span<const std::uint8_t>(raw_payload),
  };

  const auto result = DataPacketBuilder::build(input, output);

  ASSERT_FALSE(result.status.ok());
}

}  // namespace

#include <array>
#include <cstdint>

#include <gtest/gtest.h>

#include "protocol/crc32c.h"
#include "protocol/heartbeat_builder.h"

namespace {

using radar_sender::protocol::CommonHeaderV31;
using radar_sender::protocol::Crc32c;
using radar_sender::protocol::HeartbeatBuilder;
using radar_sender::protocol::HeartbeatPacketInput;
using radar_sender::protocol::HeartbeatPayloadV10;

TEST(HeartbeatBuilderTest, Builds80BytePacketAndComputesCrcOverPayloadPrefix) {
  CommonHeaderV31 common{};
  common.sequence_number = 20u;
  common.timestamp_ms = 0x0102030405060708ULL;
  common.packet_type = 0x04u;
  common.protocol_version = 0x31u;
  common.source_id = 0x11u;
  common.dest_id = 0x01u;
  common.control_epoch = 2u;

  HeartbeatPayloadV10 payload{};
  payload.system_status_alive = 1u;
  payload.system_status_state = 2u;
  payload.core_temp_x10_c = 300;
  payload.op_mode = 3u;
  payload.time_coord_source = 4u;
  payload.device_number = 5u;
  payload.time_offset_ns = -6;
  payload.error_counter_rx_control = 7u;
  payload.error_counter_tx_drop = 8u;
  payload.error_counter_crc = 9u;
  payload.error_counter_reboot = 10u;
  payload.lo_lock_flags = 11u;
  payload.supply_current_raw = 12u;
  payload.tr_comm_status = 13u;
  payload.voltage_stability_flags = 14u;
  payload.panel_temp_x10_c = 280;

  std::array<std::uint8_t, 80> output{};
  HeartbeatPacketInput input{
      .common_header = common,
      .payload = payload,
  };

  const auto result = HeartbeatBuilder::build(input, output);

  ASSERT_TRUE(result.status.ok()) << result.status.message();
  EXPECT_EQ(result.bytes_written, 80u);
  EXPECT_EQ(result.payload_len, 48u);
  EXPECT_EQ(output[16], 48u);
  EXPECT_EQ(output[17], 0u);

  const auto expected_crc = Crc32c::compute(
      std::span<const std::uint8_t>(output.data() + 32, 44));
  const std::uint32_t encoded_crc =
      static_cast<std::uint32_t>(output[76]) |
      (static_cast<std::uint32_t>(output[77]) << 8u) |
      (static_cast<std::uint32_t>(output[78]) << 16u) |
      (static_cast<std::uint32_t>(output[79]) << 24u);

  EXPECT_EQ(encoded_crc, expected_crc);
}

TEST(HeartbeatBuilderTest, KeepsSequenceIndependentFromCallerInputs) {
  std::array<std::uint8_t, 80> first{};
  std::array<std::uint8_t, 80> second{};

  HeartbeatPacketInput first_input{};
  first_input.common_header.sequence_number = 100u;
  first_input.common_header.packet_type = 0x04u;
  first_input.common_header.protocol_version = 0x31u;

  HeartbeatPacketInput second_input{};
  second_input.common_header.sequence_number = 200u;
  second_input.common_header.packet_type = 0x04u;
  second_input.common_header.protocol_version = 0x31u;

  const auto first_result = HeartbeatBuilder::build(first_input, first);
  const auto second_result = HeartbeatBuilder::build(second_input, second);

  ASSERT_TRUE(first_result.status.ok());
  ASSERT_TRUE(second_result.status.ok());
  EXPECT_NE(first[4], second[4]);
}

}  // namespace

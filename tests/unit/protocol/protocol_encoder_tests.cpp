#include <array>
#include <cstddef>
#include <cstdint>

#include <gtest/gtest.h>

#include "protocol/protocol_encoder.h"
#include "protocol/protocol_types_v31.h"

namespace {

using radar_sender::protocol::CommonHeaderV31;
using radar_sender::protocol::DataSpecificHeaderV10;
using radar_sender::protocol::ExecutionSnapshotV10;
using radar_sender::protocol::HeartbeatPayloadV10;
using radar_sender::protocol::ProtocolEncoder;

TEST(ProtocolEncoderTest, EncodesCommonHeaderAs32LittleEndianBytes) {
  CommonHeaderV31 header{};
  header.magic = 0x55AA55AAu;
  header.sequence_number = 0x01020304u;
  header.timestamp_ms = 0x0102030405060708ULL;
  header.payload_len = 0x1234u;
  header.packet_type = 0x03u;
  header.protocol_version = 0x31u;
  header.source_id = 0x11u;
  header.dest_id = 0x01u;
  header.control_epoch = 0x4321u;
  header.ext_flags = 0xFFu;
  header.reserved1 = 0xABu;
  header.reserved2 = 0x1234u;
  header.reserved3 = {0xAAu, 0xBBu, 0xCCu, 0xDDu};

  std::array<std::uint8_t, ProtocolEncoder::kCommonHeaderSize> buffer{};
  const auto status = ProtocolEncoder::encodeCommonHeader(header, buffer);

  ASSERT_TRUE(status.ok()) << status.message();
  EXPECT_EQ(buffer.size(), ProtocolEncoder::kCommonHeaderSize);
  EXPECT_EQ(buffer[0], 0xAAu);
  EXPECT_EQ(buffer[1], 0x55u);
  EXPECT_EQ(buffer[4], 0x04u);
  EXPECT_EQ(buffer[5], 0x03u);
  EXPECT_EQ(buffer[6], 0x02u);
  EXPECT_EQ(buffer[7], 0x01u);
  EXPECT_EQ(buffer[8], 0x08u);
  EXPECT_EQ(buffer[15], 0x01u);
  EXPECT_EQ(buffer[16], 0x34u);
  EXPECT_EQ(buffer[17], 0x12u);
  EXPECT_EQ(buffer[18], 0x03u);
  EXPECT_EQ(buffer[19], 0x31u);
  EXPECT_EQ(buffer[20], 0x11u);
  EXPECT_EQ(buffer[21], 0x01u);
  EXPECT_EQ(buffer[22], 0x21u);
  EXPECT_EQ(buffer[23], 0x43u);
  EXPECT_EQ(buffer[24], 0x00u);
  EXPECT_EQ(buffer[25], 0x00u);
  EXPECT_EQ(buffer[26], 0x00u);
  EXPECT_EQ(buffer[27], 0x00u);
  EXPECT_EQ(buffer[28], 0x00u);
  EXPECT_EQ(buffer[29], 0x00u);
  EXPECT_EQ(buffer[30], 0x00u);
  EXPECT_EQ(buffer[31], 0x00u);
}

TEST(ProtocolEncoderTest, EncodesDataSpecificHeaderAs40Bytes) {
  DataSpecificHeaderV10 header{};
  header.frame_counter = 1u;
  header.cpi_count = 2u;
  header.pulse_index = 3u;
  header.sample_offset = 0u;
  header.sample_count = 160u;
  header.data_timestamp_ms = 0x0102030405060708ULL;
  header.health_summary = 0x55AAu;
  header.reserved_health = 0xFFFFu;
  header.beam_id = 4u;
  header.frag_index = 0u;
  header.total_frags = 1u;
  header.tail_frag_payload_bytes = 1280u;

  std::array<std::uint8_t, ProtocolEncoder::kDataSpecificHeaderSize> buffer{};
  const auto status = ProtocolEncoder::encodeDataSpecificHeader(header, buffer);

  ASSERT_TRUE(status.ok()) << status.message();
  EXPECT_EQ(buffer.size(), ProtocolEncoder::kDataSpecificHeaderSize);
  EXPECT_EQ(buffer[0], 0x01u);
  EXPECT_EQ(buffer[4], 0x02u);
  EXPECT_EQ(buffer[8], 0x03u);
  EXPECT_EQ(buffer[12], 0x00u);
  EXPECT_EQ(buffer[16], 0xA0u);
  EXPECT_EQ(buffer[17], 0x00u);
  EXPECT_EQ(buffer[28], 0xAAu);
  EXPECT_EQ(buffer[29], 0x55u);
  EXPECT_EQ(buffer[30], 0x00u);
  EXPECT_EQ(buffer[31], 0x00u);
  EXPECT_EQ(buffer[32], 0x04u);
  EXPECT_EQ(buffer[34], 0x00u);
  EXPECT_EQ(buffer[36], 0x01u);
  EXPECT_EQ(buffer[38], 0x00u);
  EXPECT_EQ(buffer[39], 0x05u);
}

TEST(ProtocolEncoderTest, EncodesExecutionSnapshotAs40Bytes) {
  ExecutionSnapshotV10 snapshot{};
  snapshot.azimuth_angle_raw = 1;
  snapshot.elevation_angle_raw = -1;
  snapshot.work_freq_index = 2u;
  snapshot.reserved0 = 0xFFu;
  snapshot.mgc_gain_raw = 3u;
  snapshot.signal_bandwidth_raw = 4u;
  snapshot.pulse_width_raw = 5u;
  snapshot.pulse_period_raw = 6u;
  snapshot.accumulation_count = 7u;
  snapshot.tilt_sensor_x_raw = 8;
  snapshot.tilt_sensor_y_raw = -8;
  snapshot.heading_angle_raw = 9u;
  snapshot.bds_longitude_raw = 10;
  snapshot.bds_latitude_raw = -10;
  snapshot.bds_altitude_raw = 11;

  std::array<std::uint8_t, ProtocolEncoder::kExecutionSnapshotSize> buffer{};
  const auto status = ProtocolEncoder::encodeExecutionSnapshot(snapshot, buffer);

  ASSERT_TRUE(status.ok()) << status.message();
  EXPECT_EQ(buffer.size(), ProtocolEncoder::kExecutionSnapshotSize);
  EXPECT_EQ(buffer[0], 0x01u);
  EXPECT_EQ(buffer[1], 0x00u);
  EXPECT_EQ(buffer[2], 0xFFu);
  EXPECT_EQ(buffer[3], 0xFFu);
  EXPECT_EQ(buffer[4], 0x02u);
  EXPECT_EQ(buffer[5], 0x00u);
  EXPECT_EQ(buffer[6], 0x03u);
  EXPECT_EQ(buffer[7], 0x00u);
  EXPECT_EQ(buffer[24], 0x09u);
  EXPECT_EQ(buffer[32], 0xF6u);
  EXPECT_EQ(buffer[33], 0xFFu);
}

TEST(ProtocolEncoderTest, EncodesHeartbeatPayloadAs48BytesAndZeroesReservedFields) {
  HeartbeatPayloadV10 payload{};
  payload.system_status_alive = 1u;
  payload.system_status_state = 2u;
  payload.core_temp_x10_c = 300;
  payload.op_mode = 3u;
  payload.time_coord_source = 2u;
  payload.device_number = 0x01020304u;
  payload.time_offset_ns = -5;
  payload.error_counter_rx_control = 6u;
  payload.error_counter_tx_drop = 7u;
  payload.error_counter_crc = 8u;
  payload.error_counter_reboot = 9u;
  payload.lo_lock_flags = 10u;
  payload.supply_current_raw = 11u;
  payload.tr_comm_status = 12u;
  payload.reserved_align2 = 0xFFu;
  payload.voltage_stability_flags = 13u;
  payload.panel_temp_x10_c = 280;
  payload.crc32c = 0x11223344u;

  std::array<std::uint8_t, ProtocolEncoder::kHeartbeatPayloadSize> buffer{};
  const auto status = ProtocolEncoder::encodeHeartbeatPayload(payload, buffer);

  ASSERT_TRUE(status.ok()) << status.message();
  EXPECT_EQ(buffer.size(), ProtocolEncoder::kHeartbeatPayloadSize);
  EXPECT_EQ(buffer[0], 0x01u);
  EXPECT_EQ(buffer[4], 0x02u);
  EXPECT_EQ(buffer[8], 0x2Cu);
  EXPECT_EQ(buffer[9], 0x01u);
  EXPECT_EQ(buffer[10], 0x03u);
  EXPECT_EQ(buffer[11], 0x02u);
  EXPECT_EQ(buffer[12], 0x04u);
  EXPECT_EQ(buffer[15], 0x01u);
  EXPECT_EQ(buffer[16], 0xFBu);
  EXPECT_EQ(buffer[17], 0xFFu);
  EXPECT_EQ(buffer[18], 0xFFu);
  EXPECT_EQ(buffer[19], 0xFFu);
  EXPECT_EQ(buffer[36], 0x0Au);
  EXPECT_EQ(buffer[37], 0x0Bu);
  EXPECT_EQ(buffer[38], 0x0Cu);
  EXPECT_EQ(buffer[39], 0x00u);
  EXPECT_EQ(buffer[44], 0x44u);
  EXPECT_EQ(buffer[45], 0x33u);
  EXPECT_EQ(buffer[46], 0x22u);
  EXPECT_EQ(buffer[47], 0x11u);
}

}  // namespace

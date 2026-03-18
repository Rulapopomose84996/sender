#pragma once

#include <array>
#include <cstdint>

namespace radar_sender::protocol {

struct CommonHeaderV31 {
  std::uint32_t magic = 0x55AA55AAu;
  std::uint32_t sequence_number = 0u;
  std::uint64_t timestamp_ms = 0u;
  std::uint16_t payload_len = 0u;
  std::uint8_t packet_type = 0u;
  std::uint8_t protocol_version = 0x31u;
  std::uint8_t source_id = 0u;
  std::uint8_t dest_id = 0u;
  std::uint16_t control_epoch = 0u;
  std::uint8_t ext_flags = 0u;
  std::uint8_t reserved1 = 0u;
  std::uint16_t reserved2 = 0u;
  std::array<std::uint8_t, 4> reserved3{};
};

struct DataSpecificHeaderV10 {
  std::uint32_t frame_counter = 0u;
  std::uint32_t cpi_count = 0u;
  std::uint32_t pulse_index = 0u;
  std::uint32_t sample_offset = 0u;
  std::uint32_t sample_count = 0u;
  std::uint64_t data_timestamp_ms = 0u;
  std::uint16_t health_summary = 0u;
  std::uint16_t reserved_health = 0u;
  std::uint16_t beam_id = 0u;
  std::uint16_t frag_index = 0u;
  std::uint16_t total_frags = 1u;
  std::uint16_t tail_frag_payload_bytes = 0u;
};

struct ExecutionSnapshotV10 {
  std::int16_t azimuth_angle_raw = 0;
  std::int16_t elevation_angle_raw = 0;
  std::uint8_t work_freq_index = 0u;
  std::uint8_t reserved0 = 0u;
  std::uint16_t mgc_gain_raw = 0u;
  std::uint16_t signal_bandwidth_raw = 0u;
  std::uint16_t pulse_width_raw = 0u;
  std::uint16_t pulse_period_raw = 0u;
  std::uint16_t accumulation_count = 0u;
  std::int32_t tilt_sensor_x_raw = 0;
  std::int32_t tilt_sensor_y_raw = 0;
  std::uint32_t heading_angle_raw = 0u;
  std::int32_t bds_longitude_raw = 0;
  std::int32_t bds_latitude_raw = 0;
  std::int32_t bds_altitude_raw = 0;
};

struct HeartbeatPayloadV10 {
  std::uint32_t system_status_alive = 0u;
  std::uint32_t system_status_state = 0u;
  std::int16_t core_temp_x10_c = 0;
  std::uint8_t op_mode = 0u;
  std::uint8_t time_coord_source = 0u;
  std::uint32_t device_number = 0u;
  std::int32_t time_offset_ns = 0;
  std::uint32_t error_counter_rx_control = 0u;
  std::uint32_t error_counter_tx_drop = 0u;
  std::uint32_t error_counter_crc = 0u;
  std::uint32_t error_counter_reboot = 0u;
  std::uint8_t lo_lock_flags = 0u;
  std::uint8_t supply_current_raw = 0u;
  std::uint8_t tr_comm_status = 0u;
  std::uint8_t reserved_align2 = 0u;
  std::uint16_t voltage_stability_flags = 0u;
  std::int16_t panel_temp_x10_c = 0;
  std::uint32_t crc32c = 0u;
};

}  // namespace radar_sender::protocol

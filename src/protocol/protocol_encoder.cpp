#include "protocol/protocol_encoder.h"

#include <array>

#include "support/byte_writer.h"

namespace radar_sender::protocol {
namespace {

using support::AppError;
using support::Status;

template <std::size_t N>
Status zeroFill(std::span<std::uint8_t, N> buffer) {
  std::fill(buffer.begin(), buffer.end(), 0u);
  return Status::Ok();
}

Status writeI16LE(std::span<std::uint8_t> buffer, std::size_t offset, std::int16_t value) {
  return support::writeU16LE(buffer, offset, static_cast<std::uint16_t>(value))
             ? Status::Ok()
             : Status::Error(AppError::kOutOfRange, "buffer too small");
}

Status writeI32LE(std::span<std::uint8_t> buffer, std::size_t offset, std::int32_t value) {
  return support::writeU32LE(buffer, offset, static_cast<std::uint32_t>(value))
             ? Status::Ok()
             : Status::Error(AppError::kOutOfRange, "buffer too small");
}

Status writeU8(std::span<std::uint8_t> buffer, std::size_t offset, std::uint8_t value) {
  if (offset >= buffer.size()) {
    return Status::Error(AppError::kOutOfRange, "buffer too small");
  }
  buffer[offset] = value;
  return Status::Ok();
}

Status writeU16LE(std::span<std::uint8_t> buffer, std::size_t offset, std::uint16_t value) {
  return support::writeU16LE(buffer, offset, value)
             ? Status::Ok()
             : Status::Error(AppError::kOutOfRange, "buffer too small");
}

Status writeU32LE(std::span<std::uint8_t> buffer, std::size_t offset, std::uint32_t value) {
  return support::writeU32LE(buffer, offset, value)
             ? Status::Ok()
             : Status::Error(AppError::kOutOfRange, "buffer too small");
}

Status writeU64LE(std::span<std::uint8_t> buffer, std::size_t offset, std::uint64_t value) {
  return support::writeU64LE(buffer, offset, value)
             ? Status::Ok()
             : Status::Error(AppError::kOutOfRange, "buffer too small");
}

}  // namespace

support::Status ProtocolEncoder::encodeCommonHeader(
    const CommonHeaderV31& header,
    std::span<std::uint8_t, kCommonHeaderSize> buffer) {
  zeroFill(buffer);
  if (!writeU32LE(buffer, 0, header.magic).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 4, header.sequence_number).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU64LE(buffer, 8, header.timestamp_ms).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 16, header.payload_len).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU8(buffer, 18, header.packet_type).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU8(buffer, 19, header.protocol_version).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU8(buffer, 20, header.source_id).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU8(buffer, 21, header.dest_id).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 22, header.control_epoch).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  return Status::Ok();
}

support::Status ProtocolEncoder::encodeDataSpecificHeader(
    const DataSpecificHeaderV10& header,
    std::span<std::uint8_t, kDataSpecificHeaderSize> buffer) {
  zeroFill(buffer);
  if (!writeU32LE(buffer, 0, header.frame_counter).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 4, header.cpi_count).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 8, header.pulse_index).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 12, header.sample_offset).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 16, header.sample_count).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU64LE(buffer, 20, header.data_timestamp_ms).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 28, header.health_summary).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 30, 0u).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 32, header.beam_id).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 34, header.frag_index).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 36, header.total_frags).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 38, header.tail_frag_payload_bytes).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  return Status::Ok();
}

support::Status ProtocolEncoder::encodeExecutionSnapshot(
    const ExecutionSnapshotV10& snapshot,
    std::span<std::uint8_t, kExecutionSnapshotSize> buffer) {
  zeroFill(buffer);
  if (!writeI16LE(buffer, 0, snapshot.azimuth_angle_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeI16LE(buffer, 2, snapshot.elevation_angle_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU8(buffer, 4, snapshot.work_freq_index).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU8(buffer, 5, 0u).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 6, snapshot.mgc_gain_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 8, snapshot.signal_bandwidth_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 10, snapshot.pulse_width_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 12, snapshot.pulse_period_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 14, snapshot.accumulation_count).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeI32LE(buffer, 16, snapshot.tilt_sensor_x_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeI32LE(buffer, 20, snapshot.tilt_sensor_y_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 24, snapshot.heading_angle_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeI32LE(buffer, 28, snapshot.bds_longitude_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeI32LE(buffer, 32, snapshot.bds_latitude_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeI32LE(buffer, 36, snapshot.bds_altitude_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  return Status::Ok();
}

support::Status ProtocolEncoder::encodeHeartbeatPayload(
    const HeartbeatPayloadV10& payload,
    std::span<std::uint8_t, kHeartbeatPayloadSize> buffer) {
  zeroFill(buffer);
  if (!writeU32LE(buffer, 0, payload.system_status_alive).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 4, payload.system_status_state).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeI16LE(buffer, 8, payload.core_temp_x10_c).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU8(buffer, 10, payload.op_mode).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU8(buffer, 11, payload.time_coord_source).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 12, payload.device_number).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeI32LE(buffer, 16, payload.time_offset_ns).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 20, payload.error_counter_rx_control).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 24, payload.error_counter_tx_drop).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 28, payload.error_counter_crc).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 32, payload.error_counter_reboot).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU8(buffer, 36, payload.lo_lock_flags).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU8(buffer, 37, payload.supply_current_raw).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU8(buffer, 38, payload.tr_comm_status).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU8(buffer, 39, 0u).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU16LE(buffer, 40, payload.voltage_stability_flags).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeI16LE(buffer, 42, payload.panel_temp_x10_c).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  if (!writeU32LE(buffer, 44, payload.crc32c).ok()) return Status::Error(AppError::kOutOfRange, "buffer too small");
  return Status::Ok();
}

}  // namespace radar_sender::protocol

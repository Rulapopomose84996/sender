#include "protocol/data_packet_builder.h"

#include <algorithm>
#include <array>

#include "protocol/protocol_encoder.h"
#include "support/status.h"

namespace radar_sender::protocol {
namespace {

using support::AppError;
using support::Status;

constexpr std::size_t kCommonHeaderSize = ProtocolEncoder::kCommonHeaderSize;
constexpr std::size_t kDataSpecificHeaderSize = ProtocolEncoder::kDataSpecificHeaderSize;
constexpr std::size_t kExecutionSnapshotSize = ProtocolEncoder::kExecutionSnapshotSize;

std::size_t paddedPayloadSize(std::size_t raw_size) {
  const auto padding = (4u - (raw_size % 4u)) % 4u;
  return raw_size + padding;
}

}  // namespace

DataPacketBuildResult DataPacketBuilder::build(
    const DataPacketInput& input,
    std::span<std::uint8_t> output) {
  const auto raw_frag_len = paddedPayloadSize(input.raw_payload.size());
  const auto payload_len = kDataSpecificHeaderSize + kExecutionSnapshotSize + raw_frag_len;
  const auto total_size = kCommonHeaderSize + payload_len;

  if (output.size() < total_size) {
    return {
        .status = Status::Error(AppError::kOutOfRange, "output buffer too small for data packet"),
        .bytes_written = 0u,
        .payload_len = 0u,
    };
  }

  auto common = input.common_header;
  common.payload_len = static_cast<std::uint16_t>(payload_len);

  auto specific = input.specific_header;
  specific.sample_offset = 0u;
  specific.frag_index = 0u;
  specific.total_frags = 1u;
  specific.tail_frag_payload_bytes = static_cast<std::uint16_t>(input.raw_payload.size());

  std::array<std::uint8_t, kCommonHeaderSize> common_bytes{};
  std::array<std::uint8_t, kDataSpecificHeaderSize> specific_bytes{};
  std::array<std::uint8_t, kExecutionSnapshotSize> snapshot_bytes{};

  if (const auto status = ProtocolEncoder::encodeCommonHeader(common, common_bytes); !status.ok()) {
    return {.status = status};
  }
  if (const auto status = ProtocolEncoder::encodeDataSpecificHeader(specific, specific_bytes); !status.ok()) {
    return {.status = status};
  }
  if (const auto status = ProtocolEncoder::encodeExecutionSnapshot(input.snapshot, snapshot_bytes); !status.ok()) {
    return {.status = status};
  }

  std::fill(output.begin(), output.begin() + total_size, 0u);
  std::copy(common_bytes.begin(), common_bytes.end(), output.begin());
  std::copy(specific_bytes.begin(), specific_bytes.end(), output.begin() + kCommonHeaderSize);
  std::copy(snapshot_bytes.begin(), snapshot_bytes.end(), output.begin() + kCommonHeaderSize + kDataSpecificHeaderSize);
  std::copy(
      input.raw_payload.begin(),
      input.raw_payload.end(),
      output.begin() + kCommonHeaderSize + kDataSpecificHeaderSize + kExecutionSnapshotSize);

  return {
      .status = Status::Ok(),
      .bytes_written = total_size,
      .payload_len = static_cast<std::uint16_t>(payload_len),
  };
}

}  // namespace radar_sender::protocol

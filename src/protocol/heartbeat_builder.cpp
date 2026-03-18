#include "protocol/heartbeat_builder.h"

#include <algorithm>
#include <array>

#include "protocol/crc32c.h"
#include "protocol/protocol_encoder.h"
#include "support/status.h"

namespace radar_sender::protocol {
namespace {

using support::AppError;
using support::Status;

constexpr std::size_t kCommonHeaderSize = ProtocolEncoder::kCommonHeaderSize;
constexpr std::size_t kHeartbeatPayloadSize = ProtocolEncoder::kHeartbeatPayloadSize;

}  // namespace

HeartbeatPacketBuildResult HeartbeatBuilder::build(
    const HeartbeatPacketInput& input,
    std::span<std::uint8_t> output) {
  constexpr std::size_t kTotalSize = kCommonHeaderSize + kHeartbeatPayloadSize;
  if (output.size() < kTotalSize) {
    return {
        .status = Status::Error(AppError::kOutOfRange, "output buffer too small for heartbeat packet"),
        .bytes_written = 0u,
        .payload_len = 0u,
    };
  }

  auto common = input.common_header;
  common.payload_len = static_cast<std::uint16_t>(kHeartbeatPayloadSize);

  auto payload = input.payload;
  payload.reserved_align2 = 0u;
  payload.crc32c = 0u;

  std::array<std::uint8_t, kCommonHeaderSize> common_bytes{};
  std::array<std::uint8_t, kHeartbeatPayloadSize> payload_bytes{};

  if (const auto status = ProtocolEncoder::encodeHeartbeatPayload(payload, payload_bytes); !status.ok()) {
    return {.status = status};
  }

  payload.crc32c = Crc32c::compute(std::span<const std::uint8_t>(payload_bytes.data(), 44u));
  if (const auto status = ProtocolEncoder::encodeHeartbeatPayload(payload, payload_bytes); !status.ok()) {
    return {.status = status};
  }
  if (const auto status = ProtocolEncoder::encodeCommonHeader(common, common_bytes); !status.ok()) {
    return {.status = status};
  }

  std::fill(output.begin(), output.begin() + kTotalSize, 0u);
  std::copy(common_bytes.begin(), common_bytes.end(), output.begin());
  std::copy(payload_bytes.begin(), payload_bytes.end(), output.begin() + kCommonHeaderSize);

  return {
      .status = Status::Ok(),
      .bytes_written = kTotalSize,
      .payload_len = static_cast<std::uint16_t>(kHeartbeatPayloadSize),
  };
}

}  // namespace radar_sender::protocol

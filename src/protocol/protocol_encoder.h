#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "protocol/protocol_types_v31.h"
#include "support/status.h"

namespace radar_sender::protocol {

class ProtocolEncoder {
 public:
  static constexpr std::size_t kCommonHeaderSize = 32u;
  static constexpr std::size_t kDataSpecificHeaderSize = 40u;
  static constexpr std::size_t kExecutionSnapshotSize = 40u;
  static constexpr std::size_t kHeartbeatPayloadSize = 48u;

  [[nodiscard]] static support::Status encodeCommonHeader(
      const CommonHeaderV31& header,
      std::span<std::uint8_t, kCommonHeaderSize> buffer);

  [[nodiscard]] static support::Status encodeDataSpecificHeader(
      const DataSpecificHeaderV10& header,
      std::span<std::uint8_t, kDataSpecificHeaderSize> buffer);

  [[nodiscard]] static support::Status encodeExecutionSnapshot(
      const ExecutionSnapshotV10& snapshot,
      std::span<std::uint8_t, kExecutionSnapshotSize> buffer);

  [[nodiscard]] static support::Status encodeHeartbeatPayload(
      const HeartbeatPayloadV10& payload,
      std::span<std::uint8_t, kHeartbeatPayloadSize> buffer);
};

}  // namespace radar_sender::protocol

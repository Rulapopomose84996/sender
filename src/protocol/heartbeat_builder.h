#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "protocol/protocol_types_v31.h"
#include "support/status.h"

namespace radar_sender::protocol {

struct HeartbeatPacketInput {
  CommonHeaderV31 common_header{};
  HeartbeatPayloadV10 payload{};
};

struct HeartbeatPacketBuildResult {
  support::Status status = support::Status::Ok();
  std::size_t bytes_written = 0;
  std::uint16_t payload_len = 0;
};

class HeartbeatBuilder {
 public:
  [[nodiscard]] static HeartbeatPacketBuildResult build(
      const HeartbeatPacketInput& input,
      std::span<std::uint8_t> output);
};

}  // namespace radar_sender::protocol

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "protocol/protocol_types_v31.h"
#include "support/status.h"

namespace radar_sender::protocol {

struct DataPacketInput {
  CommonHeaderV31 common_header{};
  DataSpecificHeaderV10 specific_header{};
  ExecutionSnapshotV10 snapshot{};
  std::span<const std::uint8_t> raw_payload{};
};

struct DataPacketBuildResult {
  support::Status status = support::Status::Ok();
  std::size_t bytes_written = 0;
  std::uint16_t payload_len = 0;
};

class DataPacketBuilder {
 public:
  [[nodiscard]] static DataPacketBuildResult build(
      const DataPacketInput& input,
      std::span<std::uint8_t> output);
};

}  // namespace radar_sender::protocol

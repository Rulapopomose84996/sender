#pragma once

#include <cstdint>
#include <span>

namespace radar_sender::protocol {

class Crc32c {
 public:
  [[nodiscard]] static std::uint32_t compute(std::span<const std::uint8_t> data);
};

}  // namespace radar_sender::protocol

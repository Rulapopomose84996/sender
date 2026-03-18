#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace radar_sender::support {

inline bool writeU16LE(std::span<std::uint8_t> buffer, std::size_t offset, std::uint16_t value) {
  if (offset + sizeof(value) > buffer.size()) {
    return false;
  }

  buffer[offset + 0] = static_cast<std::uint8_t>(value & 0xFFu);
  buffer[offset + 1] = static_cast<std::uint8_t>((value >> 8) & 0xFFu);
  return true;
}

inline bool writeU32LE(std::span<std::uint8_t> buffer, std::size_t offset, std::uint32_t value) {
  if (offset + sizeof(value) > buffer.size()) {
    return false;
  }

  buffer[offset + 0] = static_cast<std::uint8_t>(value & 0xFFu);
  buffer[offset + 1] = static_cast<std::uint8_t>((value >> 8) & 0xFFu);
  buffer[offset + 2] = static_cast<std::uint8_t>((value >> 16) & 0xFFu);
  buffer[offset + 3] = static_cast<std::uint8_t>((value >> 24) & 0xFFu);
  return true;
}

inline bool writeU64LE(std::span<std::uint8_t> buffer, std::size_t offset, std::uint64_t value) {
  if (offset + sizeof(value) > buffer.size()) {
    return false;
  }

  for (std::size_t index = 0; index < sizeof(value); ++index) {
    buffer[offset + index] = static_cast<std::uint8_t>((value >> (index * 8)) & 0xFFu);
  }

  return true;
}

}  // namespace radar_sender::support

#include "protocol/crc32c.h"

namespace radar_sender::protocol {
namespace {

constexpr std::uint32_t kPolynomial = 0x82F63B78u;

}  // namespace

std::uint32_t Crc32c::compute(std::span<const std::uint8_t> data) {
  std::uint32_t crc = 0xFFFFFFFFu;

  for (const auto byte : data) {
    crc ^= byte;
    for (int bit = 0; bit < 8; ++bit) {
      const auto mask = static_cast<std::uint32_t>(-(static_cast<std::int32_t>(crc & 1u)));
      crc = (crc >> 1u) ^ (kPolynomial & mask);
    }
  }

  return ~crc;
}

}  // namespace radar_sender::protocol

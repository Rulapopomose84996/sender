#include <array>
#include <cstdint>
#include <span>

#include <gtest/gtest.h>

#include "protocol/crc32c.h"

namespace {

using radar_sender::protocol::Crc32c;

TEST(Crc32cTest, ComputesKnownVectorForAscii123456789) {
  constexpr std::array<std::uint8_t, 9> kInput{'1', '2', '3', '4', '5', '6', '7', '8', '9'};

  const auto crc = Crc32c::compute(kInput);

  EXPECT_EQ(crc, 0xE3069283u);
}

TEST(Crc32cTest, ReturnsDeterministicValueForSameInput) {
  constexpr std::array<std::uint8_t, 6> kInput{0x10, 0x20, 0x30, 0x40, 0x50, 0x60};

  const auto first = Crc32c::compute(kInput);
  const auto second = Crc32c::compute(kInput);

  EXPECT_EQ(first, second);
}

TEST(Crc32cTest, ReturnsZeroLengthCrcValue) {
  const std::span<const std::uint8_t> empty;

  const auto crc = Crc32c::compute(empty);

  EXPECT_EQ(crc, 0x00000000u);
}

}  // namespace

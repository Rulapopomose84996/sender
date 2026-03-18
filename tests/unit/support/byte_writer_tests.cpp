#include <array>
#include <cstdint>

#include <gtest/gtest.h>

#include "support/byte_writer.h"

namespace {

TEST(ByteWriterTest, WritesUnsignedValuesInLittleEndianOrder) {
  std::array<std::uint8_t, 14> buffer{};
  constexpr std::array<std::uint8_t, 14> expected{
      0x34, 0x12,
      0xEF, 0xCD, 0xAB, 0x89,
      0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01};

  EXPECT_TRUE(radar_sender::support::writeU16LE(buffer, 0, 0x1234));
  EXPECT_TRUE(radar_sender::support::writeU32LE(buffer, 2, 0x89ABCDEFu));
  EXPECT_TRUE(radar_sender::support::writeU64LE(buffer, 6, 0x0123456789ABCDEFULL));

  EXPECT_EQ(buffer, expected);
}

TEST(ByteWriterTest, ReturnsFalseWhenBufferIsTooSmall) {
  std::array<std::uint8_t, 3> buffer{};

  EXPECT_FALSE(radar_sender::support::writeU32LE(buffer, 0, 0x01020304u));
}

}  // namespace

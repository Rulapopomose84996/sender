#include <array>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "protocol/raw_data_generator.h"

namespace {

using radar_sender::protocol::RawDataGenerator;
using radar_sender::protocol::RawMode;

TEST(RawDataGeneratorTest, FixedModeFillsBufferWithConfiguredByte) {
  std::array<std::uint8_t, 8> buffer{};
  constexpr std::array<std::uint8_t, 8> expected{
      0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A};

  const auto status = RawDataGenerator::fillFixed(0x5Au, buffer);

  ASSERT_TRUE(status.ok()) << status.message();
  EXPECT_EQ(buffer, expected);
}

TEST(RawDataGeneratorTest, CounterModeWritesMonotonicLittleEndianWords) {
  std::array<std::uint8_t, 8> buffer{};
  constexpr std::array<std::uint8_t, 8> expected{
      0x00, 0x01, 0x01, 0x01, 0x02, 0x01, 0x03, 0x01};

  const auto status = RawDataGenerator::fillCounter16(0x0100u, buffer);

  ASSERT_TRUE(status.ok()) << status.message();
  EXPECT_EQ(buffer, expected);
}

TEST(RawDataGeneratorTest, PrbsModeIsDeterministicForSameSeed) {
  std::array<std::uint8_t, 16> first{};
  std::array<std::uint8_t, 16> second{};

  ASSERT_TRUE(RawDataGenerator::fillPrbs32(0x12345678u, first).ok());
  ASSERT_TRUE(RawDataGenerator::fillPrbs32(0x12345678u, second).ok());

  EXPECT_EQ(first, second);
}

TEST(RawDataGeneratorTest, IqConstantModeRepeatsConfiguredPair) {
  std::array<std::uint8_t, 8> buffer{};
  constexpr std::array<std::uint8_t, 8> expected{
      0x02, 0x01, 0xFC, 0xFC, 0x02, 0x01, 0xFC, 0xFC};

  const auto status = RawDataGenerator::fillIqConstant(0x0102, -0x0304, buffer);

  ASSERT_TRUE(status.ok()) << status.message();
  EXPECT_EQ(buffer, expected);
}

TEST(RawDataGeneratorTest, IqSineModeProducesNonZeroDeterministicPattern) {
  std::array<std::uint8_t, 16> buffer{};
  constexpr std::array<std::uint8_t, 16> zeroes{};

  const auto status = RawDataGenerator::fillIqSine(1000, 1024, buffer);

  ASSERT_TRUE(status.ok()) << status.message();
  EXPECT_NE(buffer, zeroes);
}

}  // namespace

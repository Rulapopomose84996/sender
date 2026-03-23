#include <gtest/gtest.h>
#include <stdexcept>

#include "demo/iq_generator.h"

TEST(IqGeneratorTest, InterleavedIqSampleUsesFourBytes) {
  EXPECT_EQ(demo::kIqSampleBytes, 4u);
}

TEST(IqGeneratorTest, GeneratedBlockMatchesRequestedSize) {
  const auto block = demo::generate_iq_block(8u);
  EXPECT_EQ(block.size(), 8u);
}

TEST(IqGeneratorTest, GeneratedBlockIsInterleavedLittleEndianIqSamples) {
  const auto block = demo::generate_iq_block(8u);

  EXPECT_EQ(block[0], std::byte{0x00});
  EXPECT_EQ(block[1], std::byte{0x00});
  EXPECT_EQ(block[2], std::byte{0x01});
  EXPECT_EQ(block[3], std::byte{0x00});
  EXPECT_EQ(block[4], std::byte{0x02});
  EXPECT_EQ(block[5], std::byte{0x00});
  EXPECT_EQ(block[6], std::byte{0x03});
  EXPECT_EQ(block[7], std::byte{0x00});
}

TEST(IqGeneratorTest, ZeroPatternProducesZeroedBlock) {
  const auto block = demo::generate_iq_block(8u, demo::Pattern::kZero);

  for (const auto byte : block) {
    EXPECT_EQ(byte, std::byte{0x00});
  }
}

TEST(IqGeneratorTest, CounterPatternDiffersFromRampPattern) {
  const auto ramp = demo::generate_iq_block(8u, demo::Pattern::kRamp);
  const auto counter = demo::generate_iq_block(8u, demo::Pattern::kCounter);

  EXPECT_NE(ramp, counter);
  EXPECT_EQ(counter[0], std::byte{0x00});
  EXPECT_EQ(counter[1], std::byte{0x00});
  EXPECT_EQ(counter[2], std::byte{0x01});
  EXPECT_EQ(counter[3], std::byte{0x00});
}

TEST(IqGeneratorTest, SinePatternIsDeterministic) {
  const auto first = demo::generate_iq_block(8u, demo::Pattern::kSine);
  const auto second = demo::generate_iq_block(8u, demo::Pattern::kSine);

  EXPECT_EQ(first, second);
  EXPECT_NE(first, demo::generate_iq_block(8u, demo::Pattern::kZero));
}

TEST(IqGeneratorTest, RejectsUnsupportedPatternValues) {
  EXPECT_THROW(static_cast<void>(demo::generate_iq_block(8u, static_cast<demo::Pattern>(255))),
               std::invalid_argument);
}

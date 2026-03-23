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

TEST(IqGeneratorTest, RejectsUnsupportedPatternValues) {
  EXPECT_THROW(static_cast<void>(demo::generate_iq_block(8u, static_cast<demo::Pattern>(255))),
               std::invalid_argument);
}

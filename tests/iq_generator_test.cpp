#include <gtest/gtest.h>

#include "demo/iq_generator.h"

TEST(IqGeneratorTest, InterleavedIqSampleUsesFourBytes) {
  EXPECT_EQ(demo::kIqSampleBytes, 4u);
}

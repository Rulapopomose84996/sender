#include <gtest/gtest.h>

#include "demo/packet_builder.h"

TEST(PacketBuilderTest, DemoHeaderIs32Bytes) {
  EXPECT_EQ(demo::kDemoHeaderSizeBytes, 32u);
}

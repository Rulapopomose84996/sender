#include <gtest/gtest.h>

#include "demo/protocol.h"

TEST(ProtocolTest, BlockSizeMustBeMultipleOfFour) {
  EXPECT_TRUE(demo::is_block_size_multiple_of_four(4096u));
}

TEST(ProtocolTest, MaximumFragmentPayloadIs1440) {
  EXPECT_EQ(demo::kMaximumFragmentPayloadBytes, 1440u);
}

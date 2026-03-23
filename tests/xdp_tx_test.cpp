#include <gtest/gtest.h>

#include "demo/xdp_tx.h"

TEST(XdpTxTest, UmemFrameSizeMatchesSpec) {
  demo::XdpTxConfig config{};
  EXPECT_EQ(config.umem_frame_size_bytes, demo::kXdpUmemFrameSizeBytes);
  EXPECT_TRUE(demo::can_use_xdp_tx(config));
}

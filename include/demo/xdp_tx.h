#pragma once

#include <cstddef>

namespace demo {

inline constexpr std::size_t kXdpUmemFrameSizeBytes = 2048;

struct XdpTxConfig {
  std::size_t umem_frame_size_bytes = kXdpUmemFrameSizeBytes;
};

inline bool can_use_xdp_tx(const XdpTxConfig& config) {
  return config.umem_frame_size_bytes == kXdpUmemFrameSizeBytes;
}

}  // namespace demo

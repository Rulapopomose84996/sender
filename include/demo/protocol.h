#pragma once

#include <cstddef>
#include <cstdint>

namespace demo {

inline constexpr std::size_t kMaximumFragmentPayloadBytes = 1440;

inline bool is_block_size_multiple_of_four(std::uint32_t block_bytes) {
  return (block_bytes % 4u) == 0u;
}

}  // namespace demo

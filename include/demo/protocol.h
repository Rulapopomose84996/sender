#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace demo {

inline constexpr std::size_t kMaximumFragmentPayloadBytes = 1440;
inline constexpr std::uint32_t kDemoHeaderMagic = 0x58445054u;
inline constexpr std::uint16_t kDemoHeaderVersion = 0x0001u;
inline constexpr std::uint16_t kDemoHeaderFirstFragmentFlag = 0x0001u;
inline constexpr std::uint16_t kDemoHeaderLastFragmentFlag = 0x0002u;
inline constexpr std::uint16_t kDemoHeaderReserved = 0x0000u;

inline bool is_block_size_multiple_of_four(std::uint32_t block_bytes) {
  return (block_bytes % 4u) == 0u;
}

struct DemoHeader {
  std::uint32_t magic = kDemoHeaderMagic;
  std::uint16_t version = kDemoHeaderVersion;
  std::uint16_t flags = 0;
  std::uint32_t stream_id = 0;
  std::uint64_t block_id = 0;
  std::uint32_t block_bytes = 0;
  std::uint16_t frag_idx = 0;
  std::uint16_t frag_count = 0;
  std::uint16_t frag_payload_bytes = 0;
  std::uint16_t reserved = kDemoHeaderReserved;
};

struct FragmentPlan {
  std::uint32_t fragment_count = 0;
  std::uint32_t tail_fragment_bytes = 0;
};

[[nodiscard]] FragmentPlan plan_fragments(std::uint32_t block_bytes);

inline std::uint16_t fragment_flags(std::uint32_t frag_idx,
                                    std::uint32_t frag_count) {
  if (frag_idx >= frag_count) {
    throw std::out_of_range("frag_idx must be less than frag_count");
  }

  std::uint16_t flags = 0;
  if (frag_idx == 0u) {
    flags |= kDemoHeaderFirstFragmentFlag;
  }
  if ((frag_idx + 1u) == frag_count) {
    flags |= kDemoHeaderLastFragmentFlag;
  }
  return flags;
}

}  // namespace demo

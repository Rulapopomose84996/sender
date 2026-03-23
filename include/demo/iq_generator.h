#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace demo {

inline constexpr std::size_t kIqSampleBytes = 4;

enum class Pattern : std::uint8_t {
  kZero = 0,
  kRamp = 1,
  kCounter = 2,
  kSine = 3,
  kRandomLite = 4,
};

[[nodiscard]] std::vector<std::byte> generate_iq_block(std::size_t block_bytes,
                                                       Pattern pattern = Pattern::kRamp);

}  // namespace demo

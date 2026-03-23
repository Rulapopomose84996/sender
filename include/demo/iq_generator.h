#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace demo {

inline constexpr std::size_t kIqSampleBytes = 4;

enum class Pattern : std::uint8_t {
  kRamp = 0,
};

[[nodiscard]] std::vector<std::byte> generate_iq_block(std::size_t block_bytes,
                                                       Pattern pattern = Pattern::kRamp);

}  // namespace demo

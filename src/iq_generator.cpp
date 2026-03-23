#include "demo/iq_generator.h"

#include <stdexcept>

#include "demo/protocol.h"

namespace demo {

std::vector<std::byte> generate_iq_block(std::size_t block_bytes, Pattern pattern) {
  if ((block_bytes % kIqSampleBytes) != 0u) {
    throw std::invalid_argument("block_bytes must be a multiple of four");
  }

  std::vector<std::byte> block(block_bytes);
  switch (pattern) {
    case Pattern::kRamp: {
      const std::size_t sample_count = block_bytes / kIqSampleBytes;
      for (std::size_t sample_idx = 0; sample_idx < sample_count; ++sample_idx) {
        const std::uint16_t i_value = static_cast<std::uint16_t>(sample_idx * 2u);
        const std::uint16_t q_value = static_cast<std::uint16_t>(sample_idx * 2u + 1u);
        const std::size_t base = sample_idx * kIqSampleBytes;

        block[base + 0] = static_cast<std::byte>(i_value & 0x00FFu);
        block[base + 1] = static_cast<std::byte>((i_value >> 8u) & 0x00FFu);
        block[base + 2] = static_cast<std::byte>(q_value & 0x00FFu);
        block[base + 3] = static_cast<std::byte>((q_value >> 8u) & 0x00FFu);
      }
      return block;
    }
  }

  throw std::invalid_argument("unsupported IQ pattern");
}

}  // namespace demo

#include "demo/iq_generator.h"

#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "demo/protocol.h"

namespace demo {

namespace {

constexpr std::array<std::pair<std::int16_t, std::int16_t>, 16> kSineLut = {{
    {0, 32767},
    {12539, 30273},
    {23170, 23170},
    {30273, 12539},
    {32767, 0},
    {30273, -12539},
    {23170, -23170},
    {12539, -30273},
    {0, -32767},
    {-12539, -30273},
    {-23170, -23170},
    {-30273, -12539},
    {-32767, 0},
    {-30273, 12539},
    {-23170, 23170},
    {-12539, 30273},
}};

void write_sample(std::vector<std::byte>& block,
                  std::size_t base,
                  std::int16_t i_value,
                  std::int16_t q_value) {
  const auto i_encoded = static_cast<std::uint16_t>(i_value);
  const auto q_encoded = static_cast<std::uint16_t>(q_value);
  block[base + 0] = static_cast<std::byte>(i_encoded & 0x00FFu);
  block[base + 1] = static_cast<std::byte>((i_encoded >> 8u) & 0x00FFu);
  block[base + 2] = static_cast<std::byte>(q_encoded & 0x00FFu);
  block[base + 3] = static_cast<std::byte>((q_encoded >> 8u) & 0x00FFu);
}

}  // namespace

std::vector<std::byte> generate_iq_block(std::size_t block_bytes, Pattern pattern) {
  if ((block_bytes % kIqSampleBytes) != 0u) {
    throw std::invalid_argument("block_bytes must be a multiple of four");
  }

  std::vector<std::byte> block(block_bytes);
  switch (pattern) {
    case Pattern::kZero: {
      return block;
    }
    case Pattern::kRamp: {
      const std::size_t sample_count = block_bytes / kIqSampleBytes;
      for (std::size_t sample_idx = 0; sample_idx < sample_count; ++sample_idx) {
        const std::uint16_t i_value = static_cast<std::uint16_t>(sample_idx * 2u);
        const std::uint16_t q_value = static_cast<std::uint16_t>(sample_idx * 2u + 1u);
        const std::size_t base = sample_idx * kIqSampleBytes;
        write_sample(block, base, static_cast<std::int16_t>(i_value),
                     static_cast<std::int16_t>(q_value));
      }
      return block;
    }
    case Pattern::kCounter: {
      const std::size_t sample_count = block_bytes / kIqSampleBytes;
      for (std::size_t sample_idx = 0; sample_idx < sample_count; ++sample_idx) {
        const auto value = static_cast<std::int16_t>(sample_idx);
        const std::size_t base = sample_idx * kIqSampleBytes;
        write_sample(block, base, value, static_cast<std::int16_t>(value + 1));
      }
      return block;
    }
    case Pattern::kSine: {
      const std::size_t sample_count = block_bytes / kIqSampleBytes;
      for (std::size_t sample_idx = 0; sample_idx < sample_count; ++sample_idx) {
        const auto [i_value, q_value] = kSineLut[sample_idx % kSineLut.size()];
        const std::size_t base = sample_idx * kIqSampleBytes;
        write_sample(block, base, i_value, q_value);
      }
      return block;
    }
    case Pattern::kRandomLite: {
      std::uint32_t state = 0x12345678u;
      const std::size_t sample_count = block_bytes / kIqSampleBytes;
      for (std::size_t sample_idx = 0; sample_idx < sample_count; ++sample_idx) {
        state = state * 1664525u + 1013904223u;
        const auto i_value = static_cast<std::int16_t>(state >> 16u);
        state = state * 1664525u + 1013904223u;
        const auto q_value = static_cast<std::int16_t>(state >> 16u);
        const std::size_t base = sample_idx * kIqSampleBytes;
        write_sample(block, base, i_value, q_value);
      }
      return block;
    }
  }

  throw std::invalid_argument("unsupported IQ pattern");
}

}  // namespace demo

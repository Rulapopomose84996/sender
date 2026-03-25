#pragma once

#include <cstdint>

namespace demo {

struct BlockBatchConfig {
  std::uint32_t max_blocks_per_batch = 8u;
  std::uint32_t max_packets_per_batch = 256u;
  std::uint32_t max_consecutive_submit_failures = 4u;
};

struct BlockBatchState {
  std::uint32_t blocks_in_batch = 0u;
  std::uint32_t packets_in_batch = 0u;
  std::uint32_t consecutive_submit_failures = 0u;
};

void reset_block_batch(BlockBatchState& state) noexcept;
void note_block_started(BlockBatchState& state) noexcept;
void note_submit_success(BlockBatchState& state) noexcept;
void note_submit_failure(BlockBatchState& state) noexcept;
[[nodiscard]] bool should_stop_batch(const BlockBatchState& state,
                                     const BlockBatchConfig& config) noexcept;
[[nodiscard]] bool can_start_next_block(const BlockBatchState& state,
                                        const BlockBatchConfig& config) noexcept;

}  // namespace demo

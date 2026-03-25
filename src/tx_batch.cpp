#include "demo/tx_batch.h"

namespace demo {

void reset_block_batch(BlockBatchState& state) noexcept {
  state.blocks_in_batch = 0u;
  state.packets_in_batch = 0u;
  state.consecutive_submit_failures = 0u;
}

void note_block_started(BlockBatchState& state) noexcept {
  ++state.blocks_in_batch;
}

void note_submit_success(BlockBatchState& state) noexcept {
  ++state.packets_in_batch;
  state.consecutive_submit_failures = 0u;
}

void note_submit_failure(BlockBatchState& state) noexcept {
  ++state.consecutive_submit_failures;
}

bool should_stop_batch(const BlockBatchState& state,
                       const BlockBatchConfig& config) noexcept {
  return state.packets_in_batch >= config.max_packets_per_batch ||
         state.consecutive_submit_failures >= config.max_consecutive_submit_failures;
}

bool can_start_next_block(const BlockBatchState& state,
                          const BlockBatchConfig& config) noexcept {
  return state.blocks_in_batch < config.max_blocks_per_batch;
}

}  // namespace demo

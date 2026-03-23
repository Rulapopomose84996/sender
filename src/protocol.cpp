#include "demo/protocol.h"

#include <stdexcept>

namespace demo {

FragmentPlan plan_fragments(std::uint32_t block_bytes) {
  if (!is_block_size_multiple_of_four(block_bytes)) {
    throw std::invalid_argument("block_bytes must be a multiple of four");
  }

  FragmentPlan plan{};
  if (block_bytes == 0u) {
    return plan;
  }

  plan.fragment_count = block_bytes / static_cast<std::uint32_t>(kMaximumFragmentPayloadBytes);
  plan.tail_fragment_bytes = block_bytes % static_cast<std::uint32_t>(kMaximumFragmentPayloadBytes);

  if (plan.tail_fragment_bytes == 0u) {
    plan.tail_fragment_bytes = static_cast<std::uint32_t>(kMaximumFragmentPayloadBytes);
  } else {
    ++plan.fragment_count;
  }

  return plan;
}

}  // namespace demo

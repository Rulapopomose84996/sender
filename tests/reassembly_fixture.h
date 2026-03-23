#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "demo/packet_builder.h"

namespace demo::test_support {

class FragmentReassemblyFixture {
 public:
  [[nodiscard]] bool append_packet(const demo::SerializedPacket& packet);
  [[nodiscard]] std::optional<std::vector<std::byte>> finish() const;

 private:
  struct State {
    std::uint32_t stream_id = 0;
    std::uint64_t block_id = 0;
    std::uint32_t block_bytes = 0;
    std::uint16_t frag_count = 0;
  };

  std::optional<State> state_;
  std::vector<bool> received_;
  std::vector<std::byte> assembled_;
  std::size_t received_count_ = 0;
};

}  // namespace demo::test_support

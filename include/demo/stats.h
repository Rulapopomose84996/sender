#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>

#include "demo/cli.h"
#include "demo/packet_builder.h"

namespace demo {

inline constexpr std::size_t kFragmentWireBytesOverhead =
    kEthernetHeaderSizeBytes + kIpv4HeaderSizeBytes + kUdpHeaderSizeBytes +
    kDemoHeaderSizeBytes + 4u + 8u + 12u;

struct BurstAccounting {
  std::uint64_t packet_count = 0;
  std::uint64_t wire_bytes = 0;

  void observe_wire_bytes(std::size_t bytes) noexcept;
  void observe_fragment_payload_bytes(std::size_t frag_payload_bytes) noexcept;
};

[[nodiscard]] std::chrono::nanoseconds target_interval_for_burst(
    const RuntimeOptions& options,
    const BurstAccounting& burst);

class StatsCollector {
 public:
  void record_burst(const BurstAccounting& burst) noexcept;
  void record_tx_error() noexcept;

  [[nodiscard]] std::uint64_t burst_count() const noexcept;
  [[nodiscard]] std::uint64_t packet_count() const noexcept;
  [[nodiscard]] std::uint64_t wire_bytes() const noexcept;
  [[nodiscard]] std::uint64_t tx_errors() const noexcept;

 private:
  std::uint64_t burst_count_ = 0;
  std::uint64_t packet_count_ = 0;
  std::uint64_t wire_bytes_ = 0;
  std::uint64_t tx_errors_ = 0;
};

}  // namespace demo

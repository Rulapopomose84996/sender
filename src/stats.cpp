#include "demo/stats.h"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace demo {

namespace {

[[nodiscard]] constexpr std::size_t fragment_wire_bytes(
    std::size_t frag_payload_bytes) noexcept {
  return kFragmentWireBytesOverhead + frag_payload_bytes;
}

[[nodiscard]] std::chrono::nanoseconds ceil_nanoseconds(long double interval_ns) {
  if (!(interval_ns > 0.0L)) {
    return std::chrono::nanoseconds{0};
  }

  const auto max_nanoseconds = std::chrono::nanoseconds::max();
  if (interval_ns >= static_cast<long double>(max_nanoseconds.count())) {
    return max_nanoseconds;
  }

  const auto rounded = static_cast<std::chrono::nanoseconds::rep>(
      std::ceil(interval_ns));
  return std::chrono::nanoseconds{rounded};
}

}  // namespace

void BurstAccounting::observe_wire_bytes(std::size_t bytes) noexcept {
  ++packet_count;
  wire_bytes += bytes;
}

void BurstAccounting::observe_fragment_payload_bytes(
    std::size_t frag_payload_bytes) noexcept {
  observe_wire_bytes(fragment_wire_bytes(frag_payload_bytes));
}

std::chrono::nanoseconds target_interval_for_burst(
    const RuntimeOptions& options,
    const BurstAccounting& burst) {
  if (is_best_effort_mode(options) || burst.packet_count == 0u) {
    return std::chrono::nanoseconds{0};
  }

  if (options.target_pps.has_value()) {
    if (*options.target_pps == 0u) {
      return std::chrono::nanoseconds{0};
    }

    const long double interval_ns =
        static_cast<long double>(burst.packet_count) * 1'000'000'000.0L /
        static_cast<long double>(*options.target_pps);
    return ceil_nanoseconds(interval_ns);
  }

  if (options.target_gbps.has_value()) {
    if (!(*options.target_gbps > 0.0)) {
      return std::chrono::nanoseconds{0};
    }

    const long double interval_ns =
        static_cast<long double>(burst.wire_bytes) * 8.0L /
        static_cast<long double>(*options.target_gbps);
    return ceil_nanoseconds(interval_ns);
  }

  return std::chrono::nanoseconds{0};
}

void StatsCollector::record_burst(const BurstAccounting& burst) noexcept {
  ++burst_count_;
  packet_count_ += burst.packet_count;
  wire_bytes_ += burst.wire_bytes;
}

void StatsCollector::record_tx_error() noexcept {
  ++tx_errors_;
}

std::uint64_t StatsCollector::burst_count() const noexcept {
  return burst_count_;
}

std::uint64_t StatsCollector::packet_count() const noexcept {
  return packet_count_;
}

std::uint64_t StatsCollector::wire_bytes() const noexcept {
  return wire_bytes_;
}

std::uint64_t StatsCollector::tx_errors() const noexcept {
  return tx_errors_;
}

}  // namespace demo

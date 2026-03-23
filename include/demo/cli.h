#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "demo/iq_generator.h"

namespace demo {

inline constexpr std::uint32_t kMaxBlockBytes = 1'250'000u;

struct RuntimeOptions {
  std::string ifname;
  std::uint32_t queue_id{};
  std::array<std::uint8_t, 6> src_mac{};
  std::array<std::uint8_t, 6> dst_mac{};
  std::array<std::uint8_t, 4> src_ip{};
  std::array<std::uint8_t, 4> dst_ip{};
  std::uint16_t src_port{};
  std::uint16_t dst_port{};
  std::uint32_t block_bytes{};
  std::uint32_t blocks_per_burst{};
  std::uint32_t burst_size{};
  std::uint32_t cpu{};
  std::uint32_t duration_sec{};
  std::uint32_t stats_interval_ms{};
  std::string pattern;
  bool require_zero_copy{true};
  std::optional<double> target_gbps;
  std::optional<std::uint64_t> target_pps;
};

[[nodiscard]] RuntimeOptions parse_args(int argc, char** argv);

[[nodiscard]] inline bool is_best_effort_mode(const RuntimeOptions& options) {
  return !options.target_gbps.has_value() && !options.target_pps.has_value();
}

}  // namespace demo

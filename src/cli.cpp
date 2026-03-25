#include "demo/cli.h"

#include <array>
#include <charconv>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

namespace demo {
namespace {

std::uint64_t parse_unsigned(std::string_view value, const char* field_name) {
  std::uint64_t parsed{};
  const auto* begin = value.data();
  const auto* end = value.data() + value.size();
  const auto result = std::from_chars(begin, end, parsed);
  if (result.ec != std::errc{} || result.ptr != end) {
    throw std::invalid_argument(std::string(field_name) + " must be an unsigned integer");
  }
  return parsed;
}

std::uint32_t parse_bounded_uint32(std::string_view value,
                                   const char* field_name,
                                   std::uint32_t minimum,
                                   std::uint32_t maximum) {
  const auto parsed = parse_unsigned(value, field_name);
  if (parsed < minimum || parsed > maximum ||
      parsed > std::numeric_limits<std::uint32_t>::max()) {
    throw std::invalid_argument(std::string(field_name) + " is out of range");
  }
  return static_cast<std::uint32_t>(parsed);
}

double parse_double(std::string_view value, const char* field_name) {
  try {
    std::string copy(value);
    std::size_t consumed = 0;
    const double parsed = std::stod(copy, &consumed);
    if (consumed != copy.size()) {
      throw std::invalid_argument(std::string(field_name) + " must be a number");
    }
    if (!std::isfinite(parsed)) {
      throw std::invalid_argument(std::string(field_name) + " must be finite");
    }
    return parsed;
  } catch (const std::invalid_argument&) {
    throw std::invalid_argument(std::string(field_name) + " must be a number");
  } catch (const std::out_of_range&) {
    throw std::invalid_argument(std::string(field_name) + " must be a number");
  }
}

std::array<std::uint8_t, 6> parse_mac(std::string_view value, const char* field_name) {
  std::array<std::uint8_t, 6> mac{};
  std::size_t start = 0;
  for (std::size_t i = 0; i < mac.size(); ++i) {
    const std::size_t end = value.find(':', start);
    const std::string_view part =
        end == std::string_view::npos ? value.substr(start) : value.substr(start, end - start);
    if (part.empty() || part.size() > 2u) {
      throw std::invalid_argument(std::string(field_name) + " must be a MAC address");
    }

    std::uint32_t parsed{};
    const auto result = std::from_chars(part.data(), part.data() + part.size(), parsed, 16);
    if (result.ec != std::errc{} || result.ptr != part.data() + part.size() || parsed > 0xFFu) {
      throw std::invalid_argument(std::string(field_name) + " must be a MAC address");
    }

    mac[i] = static_cast<std::uint8_t>(parsed);
    if (i < mac.size() - 1u) {
      if (end == std::string_view::npos) {
        throw std::invalid_argument(std::string(field_name) + " must be a MAC address");
      }
      start = end + 1u;
    } else if (end != std::string_view::npos) {
      throw std::invalid_argument(std::string(field_name) + " must be a MAC address");
    }
  }
  return mac;
}

std::array<std::uint8_t, 4> parse_ipv4(std::string_view value, const char* field_name) {
  std::array<std::uint8_t, 4> ip{};
  std::size_t start = 0;
  for (std::size_t i = 0; i < ip.size(); ++i) {
    const std::size_t end = value.find('.', start);
    const std::string_view part =
        end == std::string_view::npos ? value.substr(start) : value.substr(start, end - start);
    if (part.empty()) {
      throw std::invalid_argument(std::string(field_name) + " must be an IPv4 address");
    }

    std::uint32_t parsed{};
    const auto result = std::from_chars(part.data(), part.data() + part.size(), parsed, 10);
    if (result.ec != std::errc{} || result.ptr != part.data() + part.size() || parsed > 255u) {
      throw std::invalid_argument(std::string(field_name) + " must be an IPv4 address");
    }

    ip[i] = static_cast<std::uint8_t>(parsed);
    if (i < ip.size() - 1u) {
      if (end == std::string_view::npos) {
        throw std::invalid_argument(std::string(field_name) + " must be an IPv4 address");
      }
      start = end + 1u;
    } else if (end != std::string_view::npos) {
      throw std::invalid_argument(std::string(field_name) + " must be an IPv4 address");
    }
  }
  return ip;
}

bool is_supported_pattern(std::string_view pattern) {
  return pattern == "zero" || pattern == "counter" || pattern == "sine" ||
         pattern == "random-lite";
}

void validate_port_runtime_options(const PortRuntimeOptions& options, std::string_view prefix) {
  if (options.ifname.empty()) {
    throw std::invalid_argument(std::string(prefix) + "-ifname must not be empty");
  }
  if (options.target_gbps.has_value() && options.target_pps.has_value()) {
    throw std::invalid_argument(std::string(prefix) +
                                "-target-gbps and -target-pps are mutually exclusive");
  }
  if (options.target_gbps.has_value() && *options.target_gbps <= 0.0) {
    throw std::invalid_argument(std::string(prefix) + "-target-gbps must be positive");
  }
  if (options.target_pps.has_value() && *options.target_pps == 0u) {
    throw std::invalid_argument(std::string(prefix) + "-target-pps must be positive");
  }
}

void validate_common_runtime_options(const CommonRuntimeOptions& options) {
  if ((options.block_bytes % kIqSampleBytes) != 0u) {
    throw std::invalid_argument("--block-bytes must be a multiple of four");
  }
  if (options.blocks_per_burst == 0u) {
    throw std::invalid_argument("--blocks-per-burst must be positive");
  }
  if (options.burst_size == 0u) {
    throw std::invalid_argument("--burst-size must be positive");
  }
  if (options.duration_sec == 0u) {
    throw std::invalid_argument("--duration-sec must be positive");
  }
  if (options.stats_interval_ms == 0u) {
    throw std::invalid_argument("--stats-interval-ms must be positive");
  }
  if (!is_supported_pattern(options.pattern)) {
    throw std::invalid_argument("--pattern must be one of zero, counter, sine, random-lite");
  }
}

}  // namespace

ParsedRuntime parse_args(int argc, char** argv) {
  const auto parse_single_port = [argc, argv]() {
  RuntimeOptions options{};
  bool have_ifname = false;
  bool have_queue_id = false;
  bool have_src_mac = false;
  bool have_dst_mac = false;
  bool have_src_ip = false;
  bool have_dst_ip = false;
  bool have_src_port = false;
  bool have_dst_port = false;
  bool have_block_bytes = false;
  bool have_blocks_per_burst = false;
  bool have_burst_size = false;
  bool have_cpu = false;
  bool have_duration_sec = false;
  bool have_stats_interval_ms = false;
  bool have_pattern = false;

  for (int i = 1; i < argc; ++i) {
    const std::string_view flag{argv[i]};
    if (flag == "--require-zero-copy") {
      options.require_zero_copy = true;
      continue;
    }
    if (flag == "--run-until-stopped") {
      options.run_until_stopped = true;
      continue;
    }

    if (i + 1 >= argc) {
      throw std::invalid_argument(std::string(flag) + " requires a value");
    }

    const std::string_view value{argv[++i]};
    if (flag == "--ifname") {
      options.ifname = std::string(value);
      have_ifname = true;
    } else if (flag == "--queue-id") {
      options.queue_id = parse_bounded_uint32(value,
                                              "--queue-id",
                                              0u,
                                              std::numeric_limits<std::uint32_t>::max());
      have_queue_id = true;
    } else if (flag == "--src-mac") {
      options.src_mac = parse_mac(value, "--src-mac");
      have_src_mac = true;
    } else if (flag == "--dst-mac") {
      options.dst_mac = parse_mac(value, "--dst-mac");
      have_dst_mac = true;
    } else if (flag == "--src-ip") {
      options.src_ip = parse_ipv4(value, "--src-ip");
      have_src_ip = true;
    } else if (flag == "--dst-ip") {
      options.dst_ip = parse_ipv4(value, "--dst-ip");
      have_dst_ip = true;
    } else if (flag == "--src-port") {
      const auto parsed = parse_unsigned(value, "--src-port");
      if (parsed == 0u || parsed > 65535u) {
        throw std::invalid_argument("--src-port must be in the range 1..65535");
      }
      options.src_port = static_cast<std::uint16_t>(parsed);
      have_src_port = true;
    } else if (flag == "--dst-port") {
      const auto parsed = parse_unsigned(value, "--dst-port");
      if (parsed == 0u || parsed > 65535u) {
        throw std::invalid_argument("--dst-port must be in the range 1..65535");
      }
      options.dst_port = static_cast<std::uint16_t>(parsed);
      have_dst_port = true;
    } else if (flag == "--block-bytes") {
      options.block_bytes = parse_bounded_uint32(value, "--block-bytes", 1u, kMaxBlockBytes);
      have_block_bytes = true;
    } else if (flag == "--blocks-per-burst") {
      options.blocks_per_burst = parse_bounded_uint32(
          value, "--blocks-per-burst", 1u, std::numeric_limits<std::uint32_t>::max());
      have_blocks_per_burst = true;
    } else if (flag == "--burst-size") {
      options.burst_size =
          parse_bounded_uint32(value, "--burst-size", 1u, std::numeric_limits<std::uint32_t>::max());
      have_burst_size = true;
    } else if (flag == "--cpu") {
      options.cpu =
          parse_bounded_uint32(value, "--cpu", 0u, std::numeric_limits<std::uint32_t>::max());
      have_cpu = true;
    } else if (flag == "--duration-sec") {
      options.duration_sec = parse_bounded_uint32(
          value, "--duration-sec", 1u, std::numeric_limits<std::uint32_t>::max());
      have_duration_sec = true;
    } else if (flag == "--stats-interval-ms") {
      options.stats_interval_ms = parse_bounded_uint32(
          value, "--stats-interval-ms", 1u, std::numeric_limits<std::uint32_t>::max());
      have_stats_interval_ms = true;
    } else if (flag == "--pattern") {
      options.pattern = std::string(value);
      have_pattern = true;
    } else if (flag == "--target-gbps") {
      options.target_gbps = parse_double(value, "--target-gbps");
    } else if (flag == "--target-pps") {
      options.target_pps = parse_unsigned(value, "--target-pps");
    } else {
      throw std::invalid_argument(std::string(flag) + " is not a recognized option");
    }
  }

  if (!have_ifname || !have_queue_id || !have_src_mac || !have_dst_mac || !have_src_ip ||
      !have_dst_ip || !have_src_port || !have_dst_port || !have_block_bytes ||
      !have_blocks_per_burst || !have_burst_size || !have_cpu || !have_duration_sec ||
      !have_stats_interval_ms || !have_pattern) {
    throw std::invalid_argument("missing required CLI option");
  }

  if (options.ifname.empty()) {
    throw std::invalid_argument("--ifname must not be empty");
  }
  if ((options.block_bytes % kIqSampleBytes) != 0u) {
    throw std::invalid_argument("--block-bytes must be a multiple of four");
  }
  if (options.blocks_per_burst == 0u) {
    throw std::invalid_argument("--blocks-per-burst must be positive");
  }
  if (options.burst_size == 0u) {
    throw std::invalid_argument("--burst-size must be positive");
  }
  if (options.duration_sec == 0u) {
    throw std::invalid_argument("--duration-sec must be positive");
  }
  if (options.stats_interval_ms == 0u) {
    throw std::invalid_argument("--stats-interval-ms must be positive");
  }
  if (!is_supported_pattern(options.pattern)) {
    throw std::invalid_argument("--pattern must be one of zero, counter, sine, random-lite");
  }
  if (options.target_gbps.has_value() && options.target_pps.has_value()) {
    throw std::invalid_argument("--target-gbps and --target-pps are mutually exclusive");
  }
  if (options.target_gbps.has_value() && *options.target_gbps <= 0.0) {
    throw std::invalid_argument("--target-gbps must be positive");
  }
  if (options.target_pps.has_value() && *options.target_pps == 0u) {
    throw std::invalid_argument("--target-pps must be positive");
  }

    return options;
  };

  bool multi_port_mode = false;
  for (int i = 1; i < argc; ++i) {
    if (std::string_view{argv[i]} == "--multi-port") {
      multi_port_mode = true;
      break;
    }
  }

  if (!multi_port_mode) {
    ParsedRuntime parsed{};
    parsed.mode = RuntimeMode::kSinglePort;
    parsed.single_port = parse_single_port();
    return parsed;
  }

  CommonRuntimeOptions common{};
  std::array<PortRuntimeOptions, 3> ports{};
  std::array<bool, 3> have_ifname{};
  std::array<bool, 3> have_queue_id{};
  std::array<bool, 3> have_src_mac{};
  std::array<bool, 3> have_dst_mac{};
  std::array<bool, 3> have_src_ip{};
  std::array<bool, 3> have_dst_ip{};
  std::array<bool, 3> have_src_port{};
  std::array<bool, 3> have_dst_port{};
  std::array<bool, 3> have_cpu{};
  bool have_block_bytes = false;
  bool have_blocks_per_burst = false;
  bool have_burst_size = false;
  bool have_duration_sec = false;
  bool have_stats_interval_ms = false;
  bool have_pattern = false;

  for (int i = 1; i < argc; ++i) {
    const std::string_view flag{argv[i]};
    if (flag == "--multi-port") {
      continue;
    }
    if (flag == "--require-zero-copy") {
      common.require_zero_copy = true;
      for (auto& port : ports) {
        port.require_zero_copy = true;
      }
      continue;
    }
    if (flag == "--run-until-stopped") {
      common.run_until_stopped = true;
      continue;
    }
    if (i + 1 >= argc) {
      throw std::invalid_argument(std::string(flag) + " requires a value");
    }

    const std::string_view value{argv[++i]};
    auto try_parse_port_flag = [&](std::size_t port_index, std::string_view suffix) -> bool {
      auto& port = ports[port_index];
      if (suffix == "-ifname") {
        port.ifname = std::string(value);
        have_ifname[port_index] = true;
      } else if (suffix == "-queue-id") {
        port.queue_id = parse_bounded_uint32(value,
                                             "--portN-queue-id",
                                             0u,
                                             std::numeric_limits<std::uint32_t>::max());
        have_queue_id[port_index] = true;
      } else if (suffix == "-src-mac") {
        port.src_mac = parse_mac(value, "--portN-src-mac");
        have_src_mac[port_index] = true;
      } else if (suffix == "-dst-mac") {
        port.dst_mac = parse_mac(value, "--portN-dst-mac");
        have_dst_mac[port_index] = true;
      } else if (suffix == "-src-ip") {
        port.src_ip = parse_ipv4(value, "--portN-src-ip");
        have_src_ip[port_index] = true;
      } else if (suffix == "-dst-ip") {
        port.dst_ip = parse_ipv4(value, "--portN-dst-ip");
        have_dst_ip[port_index] = true;
      } else if (suffix == "-src-port") {
        const auto parsed = parse_unsigned(value, "--portN-src-port");
        if (parsed == 0u || parsed > 65535u) {
          throw std::invalid_argument("--portN-src-port must be in the range 1..65535");
        }
        port.src_port = static_cast<std::uint16_t>(parsed);
        have_src_port[port_index] = true;
      } else if (suffix == "-dst-port") {
        const auto parsed = parse_unsigned(value, "--portN-dst-port");
        if (parsed == 0u || parsed > 65535u) {
          throw std::invalid_argument("--portN-dst-port must be in the range 1..65535");
        }
        port.dst_port = static_cast<std::uint16_t>(parsed);
        have_dst_port[port_index] = true;
      } else if (suffix == "-cpu") {
        port.cpu = parse_bounded_uint32(
            value, "--portN-cpu", 0u, std::numeric_limits<std::uint32_t>::max());
        have_cpu[port_index] = true;
      } else if (suffix == "-target-gbps") {
        port.target_gbps = parse_double(value, "--portN-target-gbps");
      } else if (suffix == "-target-pps") {
        port.target_pps = parse_unsigned(value, "--portN-target-pps");
      } else {
        return false;
      }
      return true;
    };

    bool matched_port_flag = false;
    for (std::size_t port_index = 0; port_index < ports.size(); ++port_index) {
      const auto port_prefix = "--port" + std::to_string(port_index);
      if (flag.starts_with(port_prefix)) {
        matched_port_flag = try_parse_port_flag(port_index, flag.substr(port_prefix.size()));
        if (!matched_port_flag) {
          throw std::invalid_argument(std::string(flag) + " is not a recognized option");
        }
        break;
      }
    }
    if (matched_port_flag) {
      continue;
    }

    if (flag == "--block-bytes") {
      common.block_bytes = parse_bounded_uint32(value, "--block-bytes", 1u, kMaxBlockBytes);
      have_block_bytes = true;
    } else if (flag == "--blocks-per-burst") {
      common.blocks_per_burst = parse_bounded_uint32(
          value, "--blocks-per-burst", 1u, std::numeric_limits<std::uint32_t>::max());
      have_blocks_per_burst = true;
    } else if (flag == "--burst-size") {
      common.burst_size = parse_bounded_uint32(
          value, "--burst-size", 1u, std::numeric_limits<std::uint32_t>::max());
      have_burst_size = true;
    } else if (flag == "--duration-sec") {
      common.duration_sec = parse_bounded_uint32(
          value, "--duration-sec", 1u, std::numeric_limits<std::uint32_t>::max());
      have_duration_sec = true;
    } else if (flag == "--stats-interval-ms") {
      common.stats_interval_ms = parse_bounded_uint32(
          value, "--stats-interval-ms", 1u, std::numeric_limits<std::uint32_t>::max());
      have_stats_interval_ms = true;
    } else if (flag == "--pattern") {
      common.pattern = std::string(value);
      have_pattern = true;
    } else {
      throw std::invalid_argument(std::string(flag) + " is not a recognized option");
    }
  }

  for (std::size_t port_index = 0; port_index < ports.size(); ++port_index) {
    if (!have_ifname[port_index] || !have_queue_id[port_index] || !have_src_mac[port_index] ||
        !have_dst_mac[port_index] || !have_src_ip[port_index] || !have_dst_ip[port_index] ||
        !have_src_port[port_index] || !have_dst_port[port_index] || !have_cpu[port_index]) {
      throw std::invalid_argument("missing required CLI option");
    }
  }
  if (!have_block_bytes || !have_blocks_per_burst || !have_burst_size || !have_duration_sec ||
      !have_stats_interval_ms || !have_pattern) {
    throw std::invalid_argument("missing required CLI option");
  }

  validate_common_runtime_options(common);
  if (common.stats_interval_ms < 30000u) {
    throw std::invalid_argument("--stats-interval-ms must be at least 30000 in --multi-port mode");
  }
  for (std::size_t port_index = 0; port_index < ports.size(); ++port_index) {
    ports[port_index].require_zero_copy = common.require_zero_copy;
    validate_port_runtime_options(ports[port_index],
                                  "--port" + std::to_string(port_index));
  }

  ParsedRuntime parsed{};
  parsed.mode = RuntimeMode::kMultiPort;
  parsed.multi_port = MultiPortRuntimeOptions{
      .common = common,
      .ports = {ports.begin(), ports.end()},
  };
  return parsed;
}

}  // namespace demo

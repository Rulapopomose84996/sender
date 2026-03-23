#include "demo/cli.h"
#include "demo/iq_generator.h"
#include "demo/packet_builder.h"
#include "demo/protocol.h"
#include "demo/stats.h"
#include "demo/xdp_tx.h"

#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#if defined(__linux__)
#include <sched.h>
#endif

namespace {

using Clock = std::chrono::steady_clock;

enum class BackendPreference {
  kAuto,
  kReal,
  kMock,
};

BackendPreference read_backend_preference() {
  const char* value = std::getenv("DEMO_XDP_BACKEND");
  if (value == nullptr || std::strcmp(value, "auto") == 0) {
    return BackendPreference::kAuto;
  }
  if (std::strcmp(value, "real") == 0) {
    return BackendPreference::kReal;
  }
  if (std::strcmp(value, "mock") == 0) {
    return BackendPreference::kMock;
  }

  std::cerr << "demo_sender: warning: unrecognized DEMO_XDP_BACKEND='" << value
            << "', defaulting to auto\n";
  return BackendPreference::kAuto;
}

std::string_view backend_preference_name(BackendPreference preference) {
  switch (preference) {
    case BackendPreference::kAuto:
      return "auto";
    case BackendPreference::kReal:
      return "real";
    case BackendPreference::kMock:
      return "mock";
  }

  return "auto";
}

class MockXdpTxBackend final : public demo::IXdpTxBackend {
 public:
  std::string open(const demo::XdpTxConfig& config, demo::XdpTxMode* mode) override {
    if (config.ifname.empty()) {
      return "interface name must not be empty";
    }

    *mode = demo::XdpTxMode::kZeroCopy;
    open_count_ += 1;
    return {};
  }

  void close() override { close_count_ += 1; }

  demo::XdpTxSubmitOutcome submit(std::span<const std::byte>) override {
    submit_count_ += 1;
    return demo::XdpTxSubmitOutcome::kSubmitted;
  }

  void poll_completions() override { poll_count_ += 1; }

  std::string_view backend_name() const noexcept override { return "mock"; }
  bool is_real_backend() const noexcept override { return false; }
  std::uint64_t submit_count() const noexcept override { return submit_count_; }
  std::uint64_t poll_count() const noexcept override { return poll_count_; }

 private:
  std::uint64_t open_count_ = 0;
  std::uint64_t close_count_ = 0;
  std::uint64_t submit_count_ = 0;
  std::uint64_t poll_count_ = 0;
};

void print_usage(const char* argv0) {
  std::cout << "Usage: " << argv0 << " [options]\n"
            << "\n"
            << "Required options:\n"
            << "  --ifname IFACE\n"
            << "  --queue-id N\n"
            << "  --src-mac AA:BB:CC:DD:EE:FF\n"
            << "  --dst-mac AA:BB:CC:DD:EE:FF\n"
            << "  --src-ip A.B.C.D\n"
            << "  --dst-ip A.B.C.D\n"
            << "  --src-port N\n"
            << "  --dst-port N\n"
            << "  --block-bytes N\n"
            << "  --blocks-per-burst N\n"
            << "  --burst-size N\n"
            << "  --cpu N\n"
            << "  --duration-sec N\n"
            << "  --stats-interval-ms N\n"
            << "  --pattern zero|counter|sine|random-lite\n"
            << "\n"
            << "Optional rate targets:\n"
            << "  --target-gbps N\n"
            << "  --target-pps N\n";
}

bool pin_to_cpu(std::uint32_t cpu) {
#if defined(__linux__)
  cpu_set_t set;
  CPU_ZERO(&set);
  CPU_SET(static_cast<int>(cpu), &set);
  return sched_setaffinity(0, sizeof(set), &set) == 0;
#else
  (void)cpu;
  return false;
#endif
}

demo::LinkConfig make_link_config(const demo::RuntimeOptions& options) {
  return demo::LinkConfig{
      .src_mac = options.src_mac,
      .dst_mac = options.dst_mac,
      .src_ip = options.src_ip,
      .dst_ip = options.dst_ip,
      .src_port = options.src_port,
      .dst_port = options.dst_port,
  };
}

demo::XdpTxConfig make_tx_config(const demo::RuntimeOptions& options) {
  demo::XdpTxConfig config{};
  config.ifname = options.ifname;
  config.queue_id = options.queue_id;
  config.require_zero_copy = options.require_zero_copy;
  return config;
}

demo::Pattern select_iq_pattern(std::string_view pattern_name) {
  if (pattern_name == "zero") {
    return demo::Pattern::kZero;
  }
  if (pattern_name == "counter") {
    return demo::Pattern::kCounter;
  }
  if (pattern_name == "sine") {
    return demo::Pattern::kSine;
  }
  if (pattern_name == "random-lite") {
    return demo::Pattern::kRandomLite;
  }

  throw std::invalid_argument("unsupported IQ pattern");
}

void sleep_until_deadline(Clock::time_point deadline) {
  constexpr auto kSpinThreshold = std::chrono::microseconds{50};
  while (true) {
    const auto now = Clock::now();
    if (now >= deadline) {
      return;
    }

    const auto remaining = deadline - now;
    if (remaining > kSpinThreshold) {
      std::this_thread::sleep_for(remaining - kSpinThreshold);
      continue;
    }

    while (Clock::now() < deadline) {
      std::this_thread::yield();
    }
    return;
  }
}

void print_summary(const demo::StatsCollector& stats,
                   std::uint64_t blocks_completed,
                   std::chrono::nanoseconds elapsed,
                   const demo::XdpTxSocket& socket,
                   const demo::IXdpTxBackend& backend) {
  const long double elapsed_ns = static_cast<long double>(elapsed.count());
  const long double elapsed_sec = elapsed_ns / 1'000'000'000.0L;
  const long double avg_gbps = elapsed_sec > 0.0L
                                   ? static_cast<long double>(stats.wire_bytes()) * 8.0L /
                                         elapsed_sec / 1'000'000'000.0L
                                   : 0.0L;

  std::cout << "demo_sender: summary"
            << " backend=" << backend.backend_name()
            << " transport=" << (backend.is_real_backend() ? "real" : "mock")
            << " mode=" << (socket.mode() == demo::XdpTxMode::kZeroCopy ? "zero-copy" : "copy")
            << " blocks=" << blocks_completed
            << " bursts=" << stats.burst_count()
            << " packets=" << stats.packet_count()
            << " wire_bytes=" << stats.wire_bytes()
            << " avg_gbps=" << avg_gbps
            << " tx_errors=" << stats.tx_errors()
            << " backpressure=" << socket.counters().tx_backpressure
            << " backend_submits=" << backend.submit_count()
            << " backend_polls=" << backend.poll_count()
            << '\n';
}

std::unique_ptr<demo::IXdpTxBackend> create_backend(BackendPreference preference) {
  switch (preference) {
    case BackendPreference::kMock:
      return std::make_unique<MockXdpTxBackend>();
    case BackendPreference::kReal:
    case BackendPreference::kAuto:
      return demo::make_af_xdp_tx_backend();
  }

  return demo::make_af_xdp_tx_backend();
}

}  // namespace

int main(int argc, char** argv) {
  if (argc >= 2 && (std::string_view{argv[1]} == "--help" ||
                    std::string_view{argv[1]} == "-h")) {
    print_usage(argv[0]);
    return 0;
  }

  demo::RuntimeOptions options{};
  try {
    options = demo::parse_args(argc, argv);
  } catch (const std::exception& ex) {
    std::cerr << "demo_sender: " << ex.what() << '\n';
    print_usage(argv[0]);
    return 1;
  }

  if (!pin_to_cpu(options.cpu)) {
    std::cerr << "demo_sender: warning: failed to pin to CPU " << options.cpu << '\n';
  }

  const auto link = make_link_config(options);
  const auto tx_config = make_tx_config(options);
  const auto backend_preference = read_backend_preference();

  std::unique_ptr<demo::IXdpTxBackend> backend = create_backend(backend_preference);
  auto open_result = demo::XdpTxSocket::open(tx_config, *backend);
  if (!open_result.socket && backend_preference == BackendPreference::kAuto) {
    std::cerr << "demo_sender: real AF_XDP backend unavailable: " << open_result.error
              << "; falling back to mock\n";
    backend = create_backend(BackendPreference::kMock);
    open_result = demo::XdpTxSocket::open(tx_config, *backend);
  }

  if (!open_result.socket) {
    std::cerr << "demo_sender: " << open_result.error << '\n';
    return 1;
  }

  std::cerr << "demo_sender: backend=" << backend->backend_name()
            << " preference=" << backend_preference_name(backend_preference)
            << " transport=" << (backend->is_real_backend() ? "real" : "mock") << '\n';

  auto socket = std::move(open_result.socket);
  const auto fragment_plan = demo::plan_fragments(options.block_bytes);
  const auto iq_pattern = select_iq_pattern(options.pattern);
  const auto run_start = Clock::now();
  const auto deadline = run_start + std::chrono::seconds{options.duration_sec};
  auto next_stats_time = run_start +
                         std::chrono::milliseconds{options.stats_interval_ms};

  demo::StatsCollector stats{};
  std::uint64_t blocks_completed = 0;
  std::uint64_t current_block_id = 0;
  std::uint32_t current_frag_idx = 0;
  bool active_block = true;
  const auto current_block = demo::generate_iq_block(options.block_bytes, iq_pattern);

  while (Clock::now() < deadline) {
    const auto burst_start = Clock::now();
    demo::BurstAccounting burst{};
    std::uint32_t progressed_blocks = active_block ? 1u : 0u;

    while (burst.packet_count < options.burst_size && Clock::now() < deadline) {
      if (!active_block) {
        if (progressed_blocks >= options.blocks_per_burst) {
          break;
        }

        current_block_id = blocks_completed;
        current_frag_idx = 0;
        active_block = true;
        ++progressed_blocks;
        continue;
      }

      const std::size_t frag_offset =
          static_cast<std::size_t>(current_frag_idx) * demo::kMaximumFragmentPayloadBytes;
      const bool is_tail_fragment =
          (current_frag_idx + 1u) == fragment_plan.fragment_count;
      const std::size_t frag_payload_bytes =
          is_tail_fragment ? static_cast<std::size_t>(fragment_plan.tail_fragment_bytes)
                           : demo::kMaximumFragmentPayloadBytes;

      const demo::DemoHeader header{
          .magic = demo::kDemoHeaderMagic,
          .version = demo::kDemoHeaderVersion,
          .flags = demo::fragment_flags(current_frag_idx, fragment_plan.fragment_count),
          .stream_id = 0u,
          .block_id = current_block_id,
          .block_bytes = options.block_bytes,
          .frag_idx = static_cast<std::uint16_t>(current_frag_idx),
          .frag_count = static_cast<std::uint16_t>(fragment_plan.fragment_count),
          .frag_payload_bytes = static_cast<std::uint16_t>(frag_payload_bytes),
          .reserved = demo::kDemoHeaderReserved,
      };

      const auto payload = std::span<const std::byte>{
          current_block.data() + frag_offset, frag_payload_bytes};
      const auto packet = demo::build_packet(link, header, payload);

      const auto outcome = socket->submit(packet.bytes);
      if (outcome != demo::XdpTxSubmitOutcome::kSubmitted) {
        stats.record_tx_error();
        socket->poll_completions();
        continue;
      }

      burst.observe_fragment_payload_bytes(frag_payload_bytes);
      ++current_frag_idx;

      if (current_frag_idx >= fragment_plan.fragment_count) {
        ++blocks_completed;
        active_block = false;
      }
    }

    socket->poll_completions();
    if (burst.packet_count > 0) {
      stats.record_burst(burst);
    }

    const auto interval = demo::target_interval_for_burst(options, burst);
    if (interval.count() > 0) {
      sleep_until_deadline(burst_start + interval);
    }

    if (Clock::now() >= next_stats_time) {
      print_summary(stats, blocks_completed, Clock::now() - run_start, *socket, *backend);
      next_stats_time = Clock::now() +
                        std::chrono::milliseconds{options.stats_interval_ms};
    }
  }

  print_summary(stats, blocks_completed, Clock::now() - run_start, *socket, *backend);
  return 0;
}

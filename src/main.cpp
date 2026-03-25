#include "demo/cli.h"
#include "demo/iq_generator.h"
#include "demo/packet_builder.h"
#include "demo/protocol.h"
#include "demo/stats.h"
#include "demo/xdp_tx.h"

#include <chrono>
#include <atomic>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <iostream>
#include <limits>
#include <mutex>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#if defined(__linux__)
#include <sched.h>
#endif

namespace {

using Clock = std::chrono::steady_clock;

std::atomic<bool> g_stop_requested{false};
std::mutex g_output_mutex;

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
            << "  --run-until-stopped\n"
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

[[nodiscard]] bool should_continue_running(const Clock::time_point run_start,
                                           std::uint32_t duration_sec,
                                           bool run_until_stopped) {
  if (run_until_stopped) {
    return true;
  }
  return Clock::now() < run_start + std::chrono::seconds{duration_sec};
}

void signal_handler(int) {
  g_stop_requested.store(true);
}

void install_signal_handlers() {
  std::signal(SIGINT, signal_handler);
  std::signal(SIGTERM, signal_handler);
}

double average_gbps(std::uint64_t wire_bytes, std::chrono::nanoseconds elapsed) {
  if (elapsed.count() <= 0) {
    return 0.0;
  }
  return static_cast<double>(wire_bytes) * 8.0 / static_cast<double>(elapsed.count());
}

std::string_view status_name(demo::PortExecutionStatus status) {
  switch (status) {
    case demo::PortExecutionStatus::kOk:
      return "ok";
    case demo::PortExecutionStatus::kDegraded:
      return "degraded";
    case demo::PortExecutionStatus::kFailed:
      return "failed";
  }
  return "failed";
}

demo::PortExecutionStatus classify_status(std::uint64_t tx_errors,
                                          std::uint64_t backpressure) noexcept {
  if (tx_errors > 0 || backpressure > 0) {
    return demo::PortExecutionStatus::kDegraded;
  }
  return demo::PortExecutionStatus::kOk;
}

struct WorkerResult {
  demo::PortFinalSummary final_summary{};
  std::string backend_name = "unknown";
  std::string transport = "unknown";
  std::string mode_name = "unknown";
  std::uint64_t burst_count = 0;
  std::uint64_t blocks_completed = 0;
  std::uint64_t backend_submits = 0;
  std::uint64_t backend_polls = 0;
  bool success = false;
  std::string error;
};

demo::RuntimeOptions make_runtime_options(const demo::CommonRuntimeOptions& common,
                                          const demo::PortRuntimeOptions& port) {
  return demo::RuntimeOptions{
      .ifname = port.ifname,
      .queue_id = port.queue_id,
      .src_mac = port.src_mac,
      .dst_mac = port.dst_mac,
      .src_ip = port.src_ip,
      .dst_ip = port.dst_ip,
      .src_port = port.src_port,
      .dst_port = port.dst_port,
      .block_bytes = common.block_bytes,
      .blocks_per_burst = common.blocks_per_burst,
      .burst_size = common.burst_size,
      .cpu = port.cpu,
      .duration_sec = common.duration_sec,
      .stats_interval_ms = common.stats_interval_ms,
      .pattern = common.pattern,
      .run_until_stopped = common.run_until_stopped,
      .require_zero_copy = port.require_zero_copy,
      .target_gbps = port.target_gbps,
      .target_pps = port.target_pps,
  };
}

void print_multi_port_heartbeat(std::uint32_t port_index,
                                const demo::RuntimeOptions& options,
                                const demo::StatsCollector& stats,
                                const demo::XdpTxSocket& socket,
                                std::chrono::nanoseconds elapsed) {
  const auto status = classify_status(stats.tx_errors(), socket.counters().tx_backpressure);
  std::lock_guard<std::mutex> lock(g_output_mutex);
  std::cout << "demo_sender: kind=heartbeat"
            << " port=" << port_index
            << " ifname=" << options.ifname
            << " cpu=" << options.cpu
            << " wire_bytes=" << stats.wire_bytes()
            << " avg_gbps=" << average_gbps(stats.wire_bytes(), elapsed)
            << " tx_errors=" << stats.tx_errors()
            << " backpressure=" << socket.counters().tx_backpressure
            << " status=" << status_name(status)
            << '\n'
            << std::flush;
}

void print_multi_port_final(const WorkerResult& result) {
  std::lock_guard<std::mutex> lock(g_output_mutex);
  std::cout << "demo_sender: kind=final"
            << " port=" << result.final_summary.port_index
            << " ifname=" << result.final_summary.ifname
            << " backend=" << result.backend_name
            << " transport=" << result.transport
            << " mode=" << result.mode_name
            << " blocks=" << result.blocks_completed
            << " bursts=" << result.burst_count
            << " packets=" << result.final_summary.packet_count
            << " wire_bytes=" << result.final_summary.wire_bytes
            << " avg_gbps="
            << average_gbps(result.final_summary.wire_bytes, result.final_summary.elapsed)
            << " tx_errors=" << result.final_summary.tx_errors
            << " backpressure=" << result.final_summary.backpressure
            << " backend_submits=" << result.backend_submits
            << " backend_polls=" << result.backend_polls
            << " status=" << status_name(result.final_summary.status);
  if (!result.error.empty()) {
    std::cout << " error=\"" << result.error << "\"";
  }
  std::cout << '\n' << std::flush;
}

void print_multi_port_aggregate(const demo::AggregateFinalSummary& aggregate) {
  std::lock_guard<std::mutex> lock(g_output_mutex);
  std::cout << "demo_sender: kind=aggregate"
            << " ports=" << aggregate.port_count
            << " packets=" << aggregate.packet_count
            << " wire_bytes=" << aggregate.wire_bytes
            << " aggregate_avg_gbps=" << aggregate.avg_gbps
            << " tx_errors=" << aggregate.tx_errors
            << " backpressure=" << aggregate.backpressure
            << " status=" << status_name(aggregate.status)
            << '\n'
            << std::flush;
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
            << '\n'
            << std::flush;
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

int run_single_port(const demo::RuntimeOptions& options, BackendPreference backend_preference) {
  if (!pin_to_cpu(options.cpu)) {
    std::cerr << "demo_sender: warning: failed to pin to CPU " << options.cpu << '\n';
  }

  const auto link = make_link_config(options);
  const auto tx_config = make_tx_config(options);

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
  auto next_stats_time = run_start +
                         std::chrono::milliseconds{options.stats_interval_ms};

  demo::StatsCollector stats{};
  demo::SubmitBatchState submit_batch_state{};
  std::uint64_t blocks_completed = 0;
  std::uint64_t current_block_id = 0;
  std::uint32_t current_frag_idx = 0;
  bool active_block = true;
  const auto current_block = demo::generate_iq_block(options.block_bytes, iq_pattern);
  std::array<std::byte, 1514u> packet_storage{};

  while (should_continue_running(run_start, options.duration_sec, options.run_until_stopped) &&
         !g_stop_requested.load()) {
    const auto burst_start = Clock::now();
    demo::BurstAccounting burst{};
    std::uint32_t progressed_blocks = active_block ? 1u : 0u;

    while (burst.packet_count < options.burst_size &&
           should_continue_running(run_start, options.duration_sec, options.run_until_stopped) &&
           !g_stop_requested.load()) {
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
      const auto packet = demo::build_packet_inplace(packet_storage, link, header, payload);

      const auto outcome = socket->submit(
          std::span<const std::byte>{packet_storage.data(), packet.frame_length});
      if (outcome != demo::XdpTxSubmitOutcome::kSubmitted) {
        stats.record_tx_error();
        if (demo::should_poll_after_submit(submit_batch_state, outcome)) {
          socket->poll_completions();
          demo::note_poll_completed(submit_batch_state);
        }
        continue;
      }

      if (demo::should_poll_after_submit(submit_batch_state, outcome)) {
        socket->poll_completions();
        demo::note_poll_completed(submit_batch_state);
      }

      burst.observe_fragment_payload_bytes(frag_payload_bytes);
      ++current_frag_idx;

      if (current_frag_idx >= fragment_plan.fragment_count) {
        ++blocks_completed;
        active_block = false;
      }
    }

    if (demo::should_poll_at_burst_end(submit_batch_state)) {
      socket->poll_completions();
      demo::note_poll_completed(submit_batch_state);
    }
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

WorkerResult run_multi_port_worker(std::uint32_t port_index,
                                   const demo::RuntimeOptions& options,
                                   BackendPreference backend_preference,
                                   std::atomic<bool>& stop_requested) {
  WorkerResult result{};
  result.final_summary.port_index = port_index;
  result.final_summary.ifname = options.ifname;

  if (!pin_to_cpu(options.cpu)) {
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::cerr << "demo_sender: warning: failed to pin port " << port_index << " to CPU "
              << options.cpu << '\n';
  }

  const auto link = make_link_config(options);
  const auto tx_config = make_tx_config(options);

  std::unique_ptr<demo::IXdpTxBackend> backend = create_backend(backend_preference);
  auto open_result = demo::XdpTxSocket::open(tx_config, *backend);
  if (!open_result.socket && backend_preference == BackendPreference::kAuto) {
    std::lock_guard<std::mutex> lock(g_output_mutex);
    std::cerr << "demo_sender: port=" << port_index
              << " real AF_XDP backend unavailable: " << open_result.error
              << "; falling back to mock\n";
    backend = create_backend(BackendPreference::kMock);
    open_result = demo::XdpTxSocket::open(tx_config, *backend);
  }

  if (!open_result.socket) {
    result.success = false;
    result.error = open_result.error;
    result.final_summary.status = demo::PortExecutionStatus::kFailed;
    stop_requested.store(true);
    return result;
  }

  result.backend_name = std::string(backend->backend_name());
  result.transport = backend->is_real_backend() ? "real" : "mock";
  result.mode_name =
      open_result.socket->mode() == demo::XdpTxMode::kZeroCopy ? "zero-copy" : "copy";

  auto socket = std::move(open_result.socket);
  const auto fragment_plan = demo::plan_fragments(options.block_bytes);
  const auto iq_pattern = select_iq_pattern(options.pattern);
  const auto run_start = Clock::now();
  auto next_stats_time = run_start +
                         std::chrono::milliseconds{options.stats_interval_ms};

  demo::StatsCollector stats{};
  demo::SubmitBatchState submit_batch_state{};
  std::uint64_t blocks_completed = 0;
  std::uint64_t current_block_id = 0;
  std::uint32_t current_frag_idx = 0;
  bool active_block = true;
  const auto current_block = demo::generate_iq_block(options.block_bytes, iq_pattern);
  std::array<std::byte, 1514u> packet_storage{};

  while (should_continue_running(run_start, options.duration_sec, options.run_until_stopped) &&
         !stop_requested.load()) {
    const auto burst_start = Clock::now();
    demo::BurstAccounting burst{};
    std::uint32_t progressed_blocks = active_block ? 1u : 0u;

    while (burst.packet_count < options.burst_size &&
           should_continue_running(run_start, options.duration_sec, options.run_until_stopped) &&
           !stop_requested.load()) {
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
      const auto packet = demo::build_packet_inplace(packet_storage, link, header, payload);

      const auto outcome = socket->submit(
          std::span<const std::byte>{packet_storage.data(), packet.frame_length});
      if (outcome != demo::XdpTxSubmitOutcome::kSubmitted) {
        stats.record_tx_error();
        if (demo::should_poll_after_submit(submit_batch_state, outcome)) {
          socket->poll_completions();
          demo::note_poll_completed(submit_batch_state);
        }
        continue;
      }

      if (demo::should_poll_after_submit(submit_batch_state, outcome)) {
        socket->poll_completions();
        demo::note_poll_completed(submit_batch_state);
      }

      burst.observe_fragment_payload_bytes(frag_payload_bytes);
      ++current_frag_idx;

      if (current_frag_idx >= fragment_plan.fragment_count) {
        ++blocks_completed;
        active_block = false;
      }
    }

    if (demo::should_poll_at_burst_end(submit_batch_state)) {
      socket->poll_completions();
      demo::note_poll_completed(submit_batch_state);
    }
    if (burst.packet_count > 0) {
      stats.record_burst(burst);
    }

    const auto interval = demo::target_interval_for_burst(options, burst);
    if (interval.count() > 0) {
      sleep_until_deadline(burst_start + interval);
    }

    if (Clock::now() >= next_stats_time) {
      print_multi_port_heartbeat(port_index, options, stats, *socket, Clock::now() - run_start);
      next_stats_time = Clock::now() +
                        std::chrono::milliseconds{options.stats_interval_ms};
    }
  }

  result.final_summary.elapsed = Clock::now() - run_start;
  result.final_summary.packet_count = stats.packet_count();
  result.final_summary.wire_bytes = stats.wire_bytes();
  result.final_summary.tx_errors = stats.tx_errors();
  result.final_summary.backpressure = socket->counters().tx_backpressure;
  result.final_summary.status =
      classify_status(stats.tx_errors(), socket->counters().tx_backpressure);
  result.burst_count = stats.burst_count();
  result.blocks_completed = blocks_completed;
  result.backend_submits = backend->submit_count();
  result.backend_polls = backend->poll_count();
  result.success = true;
  return result;
}

int run_multi_port(const demo::MultiPortRuntimeOptions& options,
                   BackendPreference backend_preference) {
  g_stop_requested.store(false);

  std::vector<WorkerResult> results(options.ports.size());
  std::vector<std::thread> workers;
  workers.reserve(options.ports.size());

  for (std::size_t i = 0; i < options.ports.size(); ++i) {
    workers.emplace_back([&, i]() {
      results[i] = run_multi_port_worker(
          static_cast<std::uint32_t>(i),
          make_runtime_options(options.common, options.ports[i]),
          backend_preference,
          g_stop_requested);
      if (!results[i].success) {
        g_stop_requested.store(true);
      }
    });
  }

  for (auto& worker : workers) {
    worker.join();
  }

  std::vector<demo::PortFinalSummary> summaries;
  summaries.reserve(results.size());
  bool any_failure = false;
  for (const auto& result : results) {
    print_multi_port_final(result);
    summaries.push_back(result.final_summary);
    any_failure = any_failure || !result.success ||
                  result.final_summary.status == demo::PortExecutionStatus::kFailed;
  }

  auto aggregate = demo::aggregate_final_summary(summaries);
  if (any_failure) {
    aggregate.status = demo::PortExecutionStatus::kFailed;
  }
  print_multi_port_aggregate(aggregate);
  return any_failure ? 1 : 0;
}

}  // namespace

int main(int argc, char** argv) {
  install_signal_handlers();
  if (argc >= 2 && (std::string_view{argv[1]} == "--help" ||
                    std::string_view{argv[1]} == "-h")) {
    print_usage(argv[0]);
    return 0;
  }

  demo::ParsedRuntime parsed{};
  try {
    parsed = demo::parse_args(argc, argv);
  } catch (const std::exception& ex) {
    std::cerr << "demo_sender: " << ex.what() << '\n';
    print_usage(argv[0]);
    return 1;
  }

  if (parsed.mode == demo::RuntimeMode::kMultiPort) {
    if (!parsed.multi_port.has_value()) {
      std::cerr << "demo_sender: multi-port runtime options missing\n";
      return 1;
    }
    return run_multi_port(*parsed.multi_port, read_backend_preference());
  }

  if (!parsed.single_port.has_value()) {
    std::cerr << "demo_sender: single-port runtime options missing\n";
    return 1;
  }
  const auto& options = *parsed.single_port;
  return run_single_port(options, read_backend_preference());
}

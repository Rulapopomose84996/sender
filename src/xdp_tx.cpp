#include "demo/xdp_tx.h"

#include <atomic>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <linux/if_xdp.h>
#include <net/if.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <unistd.h>

namespace demo {
namespace {

template <typename T>
T load_atomic(const T* value) {
  return std::atomic_ref<T>(const_cast<T&>(*value)).load(std::memory_order_acquire);
}

template <typename T>
void store_atomic(T* value, T desired) {
  std::atomic_ref<T>(*value).store(desired, std::memory_order_release);
}

std::string errno_message(std::string_view prefix) {
  return std::string(prefix) + ": " + std::strerror(errno);
}

std::size_t page_size() {
  static const std::size_t size = []() {
    const long value = ::sysconf(_SC_PAGESIZE);
    if (value <= 0) {
      return std::size_t{4096};
    }
    return static_cast<std::size_t>(value);
  }();
  return size;
}

std::size_t align_up(std::size_t value, std::size_t alignment) {
  if (alignment == 0u) {
    return value;
  }

  const std::size_t remainder = value % alignment;
  if (remainder == 0u) {
    return value;
  }
  return value + (alignment - remainder);
}

template <typename DescT>
struct RingView {
  void* base = nullptr;
  std::uint32_t* producer = nullptr;
  std::uint32_t* consumer = nullptr;
  std::uint32_t* flags = nullptr;
  DescT* desc = nullptr;
  std::size_t length = 0;
  std::uint32_t mask = 0;
};

template <typename DescT>
std::string map_ring(int socket_fd,
                     const char* ring_name,
                     std::uint64_t ring_offset,
                     std::size_t ring_size,
                     const xdp_ring_offset& offsets,
                     RingView<DescT>* ring) {
  if (ring_size == 0u || (ring_size & (ring_size - 1u)) != 0u) {
    return std::string(ring_name) + " ring size must be a non-zero power of two";
  }

  const std::size_t required_bytes =
      align_up(static_cast<std::size_t>(offsets.desc), page_size()) +
      ring_size * sizeof(DescT);

  void* base = ::mmap(nullptr,
                      required_bytes,
                      PROT_READ | PROT_WRITE,
                      MAP_SHARED,
                      socket_fd,
                      static_cast<off_t>(ring_offset));
  if (base == MAP_FAILED) {
    return errno_message(std::string(ring_name) + " ring mmap failed");
  }

  auto* base_bytes = static_cast<std::byte*>(base);
  ring->base = base;
  ring->length = required_bytes;
  ring->producer = reinterpret_cast<std::uint32_t*>(base_bytes + offsets.producer);
  ring->consumer = reinterpret_cast<std::uint32_t*>(base_bytes + offsets.consumer);
  ring->flags = reinterpret_cast<std::uint32_t*>(base_bytes + offsets.flags);
  ring->desc = reinterpret_cast<DescT*>(base_bytes + offsets.desc);
  ring->mask = static_cast<std::uint32_t>(ring_size - 1u);
  return {};
}

void unmap_ring(void* base, std::size_t length) {
  if (base != nullptr && length != 0u) {
    ::munmap(base, length);
  }
}

class AfXdpTxBackend final : public IXdpTxBackend {
 public:
  std::string open(const XdpTxConfig& config, XdpTxMode* mode) override {
    close();

    if (config.ifname.empty()) {
      return "interface name must not be empty";
    }
    if (config.umem_frame_size_bytes == 0u || config.umem_frame_count == 0u) {
      return "UMEM frame configuration must be non-zero";
    }
    if (config.umem_frame_size_bytes != 2048u && config.umem_frame_size_bytes != 4096u) {
      return "UMEM frame size must be 2048 or 4096 bytes";
    }
    if (!can_use_xdp_tx(config)) {
      return "AF_XDP configuration does not match the frozen runtime layout";
    }

    config_ = config;

    const unsigned int ifindex = ::if_nametoindex(config.ifname.c_str());
    if (ifindex == 0u) {
      return errno_message("if_nametoindex failed");
    }

    socket_fd_ = ::socket(AF_XDP, SOCK_RAW, 0);
    if (socket_fd_ < 0) {
      return errno_message("AF_XDP socket creation failed");
    }

    const std::size_t umem_bytes =
        config.umem_frame_size_bytes * config.umem_frame_count;
    umem_bytes_ = static_cast<std::uint64_t>(umem_bytes);
    if (posix_memalign(&umem_, page_size(), umem_bytes) != 0) {
      close();
      return "failed to allocate UMEM";
    }
    std::memset(umem_, 0, umem_bytes);

    xdp_umem_reg umem_reg{};
    umem_reg.addr = reinterpret_cast<std::uint64_t>(umem_);
    umem_reg.len = static_cast<std::uint64_t>(umem_bytes);
    umem_reg.chunk_size = static_cast<std::uint32_t>(config.umem_frame_size_bytes);
    umem_reg.headroom = static_cast<std::uint32_t>(config.umem_headroom_bytes);
    umem_reg.flags = 0u;
    umem_reg.tx_metadata_len = 0u;
    if (::setsockopt(socket_fd_,
                     SOL_XDP,
                     XDP_UMEM_REG,
                     &umem_reg,
                     sizeof(umem_reg)) != 0) {
      const std::string message = errno_message("XDP_UMEM_REG failed");
      close();
      return message;
    }

    const std::uint32_t fill_ring_size = static_cast<std::uint32_t>(config.fill_ring_size);
    const std::uint32_t completion_ring_size =
        static_cast<std::uint32_t>(config.completion_ring_size);
    const std::uint32_t tx_ring_size = static_cast<std::uint32_t>(config.tx_ring_size);

    if (::setsockopt(socket_fd_,
                     SOL_XDP,
                     XDP_UMEM_FILL_RING,
                     &fill_ring_size,
                     sizeof(fill_ring_size)) != 0) {
      const std::string message = errno_message("XDP_UMEM_FILL_RING failed");
      close();
      return message;
    }

    if (::setsockopt(socket_fd_,
                     SOL_XDP,
                     XDP_UMEM_COMPLETION_RING,
                     &completion_ring_size,
                     sizeof(completion_ring_size)) != 0) {
      const std::string message = errno_message("XDP_UMEM_COMPLETION_RING failed");
      close();
      return message;
    }

    if (::setsockopt(socket_fd_,
                     SOL_XDP,
                     XDP_TX_RING,
                     &tx_ring_size,
                     sizeof(tx_ring_size)) != 0) {
      const std::string message = errno_message("XDP_TX_RING failed");
      close();
      return message;
    }

    sockaddr_xdp address{};
    address.sxdp_family = AF_XDP;
    address.sxdp_ifindex = ifindex;
    address.sxdp_queue_id = config.queue_id;
    address.sxdp_flags = XDP_USE_NEED_WAKEUP;
    address.sxdp_shared_umem_fd = 0;
    if (config.require_zero_copy) {
      address.sxdp_flags |= XDP_ZEROCOPY;
    } else {
      address.sxdp_flags |= XDP_COPY;
    }

    if (::bind(socket_fd_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
      const std::string message = errno_message("AF_XDP bind failed");
      close();
      return message;
    }

    xdp_options options{};
    socklen_t options_len = sizeof(options);
    if (::getsockopt(socket_fd_, SOL_XDP, XDP_OPTIONS, &options, &options_len) != 0) {
      const std::string message = errno_message("XDP_OPTIONS query failed");
      close();
      return message;
    }

    *mode = (options.flags & XDP_OPTIONS_ZEROCOPY) != 0 ? XdpTxMode::kZeroCopy
                                                        : XdpTxMode::kCopy;

    if (config.require_zero_copy && *mode != XdpTxMode::kZeroCopy) {
      close();
      return "AF_XDP bind completed in copy mode, but zero-copy is required";
    }

    xdp_mmap_offsets offsets{};
    socklen_t offsets_len = sizeof(offsets);
    if (::getsockopt(socket_fd_,
                     SOL_XDP,
                     XDP_MMAP_OFFSETS,
                     &offsets,
                     &offsets_len) != 0) {
      const std::string message = errno_message("XDP_MMAP_OFFSETS query failed");
      close();
      return message;
    }

    std::string ring_error = map_ring(socket_fd_,
                                      "fill",
                                      XDP_UMEM_PGOFF_FILL_RING,
                                      config.fill_ring_size,
                                      offsets.fr,
                                      &fill_ring_);
    if (!ring_error.empty()) {
      close();
      return ring_error;
    }

    ring_error = map_ring(socket_fd_,
                          "completion",
                          XDP_UMEM_PGOFF_COMPLETION_RING,
                          config.completion_ring_size,
                          offsets.cr,
                          &completion_ring_);
    if (!ring_error.empty()) {
      close();
      return ring_error;
    }

    ring_error = map_ring(socket_fd_,
                          "tx",
                          XDP_PGOFF_TX_RING,
                          config.tx_ring_size,
                          offsets.tx,
                          &tx_ring_);
    if (!ring_error.empty()) {
      close();
      return ring_error;
    }

    free_frames_.reserve(config.umem_frame_count);
    for (std::size_t i = 0; i < config.umem_frame_count; ++i) {
      free_frames_.push_back(static_cast<std::uint64_t>(i * config.umem_frame_size_bytes));
    }

    closed_ = false;
    ++open_count_;
    return {};
  }

  void close() override {
    const bool was_open = !closed_;
    if (closed_ && socket_fd_ < 0 && umem_ == nullptr && fill_ring_.base == nullptr &&
        completion_ring_.base == nullptr && tx_ring_.base == nullptr) {
      return;
    }

    closed_ = true;
    if (was_open) {
      ++close_count_;
    }

    unmap_ring(fill_ring_.base, fill_ring_.length);
    unmap_ring(completion_ring_.base, completion_ring_.length);
    unmap_ring(tx_ring_.base, tx_ring_.length);
    fill_ring_ = {};
    completion_ring_ = {};
    tx_ring_ = {};
    free_frames_.clear();
    umem_bytes_ = 0u;

    if (socket_fd_ >= 0) {
      ::close(socket_fd_);
      socket_fd_ = -1;
    }

    std::free(umem_);
    umem_ = nullptr;
  }

  XdpTxSubmitOutcome submit(std::span<const std::byte> packet) override {
    ++submit_count_;
    if (closed_ || socket_fd_ < 0) {
      return XdpTxSubmitOutcome::kClosed;
    }
    if (packet.size() > max_packet_bytes()) {
      return XdpTxSubmitOutcome::kNoFreeFrame;
    }
    if (free_frames_.empty()) {
      return XdpTxSubmitOutcome::kNoFreeFrame;
    }

    const std::uint32_t tx_prod = load_atomic(tx_ring_.producer);
    const std::uint32_t tx_cons = load_atomic(tx_ring_.consumer);
    if ((tx_prod - tx_cons) >= tx_ring_size()) {
      return XdpTxSubmitOutcome::kTxRingExhausted;
    }

    const std::uint64_t frame_base = free_frames_.back();
    free_frames_.pop_back();
    const std::uint64_t packet_addr = frame_base + config_.umem_headroom_bytes;
    auto* frame_data = static_cast<std::byte*>(umem_) + frame_base + config_.umem_headroom_bytes;
    if (!packet.empty()) {
      std::memcpy(frame_data, packet.data(), packet.size());
    }

    const bool was_empty = (tx_prod == tx_cons);
    const std::uint32_t slot = tx_prod & tx_ring_.mask;
    tx_ring_.desc[slot].addr = packet_addr;
    tx_ring_.desc[slot].len = static_cast<std::uint32_t>(packet.size());
    tx_ring_.desc[slot].options = 0u;
    store_atomic(tx_ring_.producer, tx_prod + 1u);

    maybe_wakeup_driver(was_empty);
    return XdpTxSubmitOutcome::kSubmitted;
  }

  void poll_completions() override {
    ++poll_count_;
    if (closed_ || socket_fd_ < 0) {
      return;
    }

    const std::uint32_t comp_prod = load_atomic(completion_ring_.producer);
    std::uint32_t comp_cons = load_atomic(completion_ring_.consumer);
    while (comp_cons != comp_prod) {
      const std::uint64_t packet_addr = completion_ring_.desc[comp_cons & completion_ring_.mask];
      std::uint64_t frame_base = 0u;
      if (is_valid_completion_addr(packet_addr, &frame_base)) {
        free_frames_.push_back(frame_base);
      } else {
        ++invalid_completion_count_;
      }
      ++comp_cons;
    }

    if (comp_cons != load_atomic(completion_ring_.consumer)) {
      store_atomic(completion_ring_.consumer, comp_cons);
    }
  }

  std::string_view backend_name() const noexcept override { return "af_xdp"; }
  bool is_real_backend() const noexcept override { return true; }
  std::uint64_t submit_count() const noexcept override { return submit_count_; }
  std::uint64_t poll_count() const noexcept override { return poll_count_; }

 private:
  struct RingState {
    void* base = nullptr;
    std::size_t length = 0;
  };

  std::size_t tx_ring_size() const noexcept { return config_.tx_ring_size; }
  std::size_t max_packet_bytes() const noexcept {
    if (config_.umem_frame_size_bytes <= config_.umem_headroom_bytes) {
      return 0u;
    }
    return config_.umem_frame_size_bytes - config_.umem_headroom_bytes;
  }

  bool is_valid_completion_addr(std::uint64_t packet_addr,
                                std::uint64_t* frame_base) const noexcept {
    if (packet_addr < config_.umem_headroom_bytes || umem_bytes_ == 0u) {
      return false;
    }

    const std::uint64_t base_addr = packet_addr - config_.umem_headroom_bytes;
    if (base_addr >= umem_bytes_) {
      return false;
    }
    if ((base_addr % config_.umem_frame_size_bytes) != 0u) {
      return false;
    }

    *frame_base = base_addr;
    return true;
  }

  void maybe_wakeup_driver(bool force) {
    const bool need_wakeup = (load_atomic(tx_ring_.flags) & XDP_RING_NEED_WAKEUP) != 0u;
    if (!force && !need_wakeup) {
      return;
    }

    const int rc = ::sendto(socket_fd_, nullptr, 0, MSG_DONTWAIT, nullptr, 0);
    if (rc < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
      wakeup_failures_ += 1;
    }
  }

  bool closed_ = true;
  int socket_fd_ = -1;
  void* umem_ = nullptr;
  std::uint64_t umem_bytes_ = 0;
  RingView<std::uint64_t> fill_ring_{};
  RingView<std::uint64_t> completion_ring_{};
  RingView<xdp_desc> tx_ring_{};
  XdpTxConfig config_{};
  std::vector<std::uint64_t> free_frames_{};
  std::uint64_t open_count_ = 0;
  std::uint64_t close_count_ = 0;
  std::uint64_t submit_count_ = 0;
  std::uint64_t poll_count_ = 0;
  std::uint64_t wakeup_failures_ = 0;
  std::uint64_t invalid_completion_count_ = 0;
};

}  // namespace

bool should_poll_after_submit(SubmitBatchState& state,
                              XdpTxSubmitOutcome outcome,
                              std::uint32_t submit_batch_threshold,
                              std::uint32_t failure_poll_threshold) noexcept {
  switch (outcome) {
    case XdpTxSubmitOutcome::kSubmitted:
      ++state.submits_since_poll;
      state.consecutive_failures = 0u;
      return state.submits_since_poll >= submit_batch_threshold;
    case XdpTxSubmitOutcome::kTxRingExhausted:
    case XdpTxSubmitOutcome::kNoFreeFrame:
      ++state.consecutive_failures;
      return state.consecutive_failures >= failure_poll_threshold;
    case XdpTxSubmitOutcome::kClosed:
      return false;
  }
  return false;
}

bool should_poll_at_burst_end(const SubmitBatchState& state) noexcept {
  return state.submits_since_poll > 0u || state.consecutive_failures > 0u;
}

void note_poll_completed(SubmitBatchState& state) noexcept {
  state.submits_since_poll = 0u;
  state.consecutive_failures = 0u;
}

XdpTxSocket::XdpTxSocket(XdpTxConfig config, XdpTxMode mode, IXdpTxBackend* backend)
    : config_(std::move(config)), mode_(mode), backend_(backend) {}

XdpTxSocket::~XdpTxSocket() {
  close();
}

XdpTxOpenResult XdpTxSocket::open(const XdpTxConfig& config, IXdpTxBackend& backend) {
  XdpTxMode mode = XdpTxMode::kZeroCopy;
  const std::string backend_error = backend.open(config, &mode);
  if (!backend_error.empty()) {
    return {.socket = nullptr, .error = backend_error};
  }

  if (config.require_zero_copy && mode != XdpTxMode::kZeroCopy) {
    backend.close();
    return {.socket = nullptr, .error = "AF_XDP backend reported copy mode, but zero-copy is required"};
  }

  XdpTxOpenResult result;
  result.socket.reset(new XdpTxSocket(config, mode, &backend));
  return result;
}

void XdpTxSocket::close() {
  if (closed_) {
    return;
  }

  closed_ = true;
  if (backend_ != nullptr) {
    backend_->close();
    backend_ = nullptr;
  }
}

XdpTxSubmitOutcome XdpTxSocket::submit(std::span<const std::byte> packet) {
  if (closed_ || backend_ == nullptr) {
    return XdpTxSubmitOutcome::kClosed;
  }

  const auto outcome = backend_->submit(packet);
  if (outcome == XdpTxSubmitOutcome::kTxRingExhausted ||
      outcome == XdpTxSubmitOutcome::kNoFreeFrame) {
    ++counters_.tx_backpressure;
  }

  return outcome;
}

void XdpTxSocket::poll_completions() {
  if (closed_ || backend_ == nullptr) {
    return;
  }

  backend_->poll_completions();
}

const XdpTxConfig& XdpTxSocket::config() const {
  return config_;
}

const XdpTxCounters& XdpTxSocket::counters() const {
  return counters_;
}

XdpTxMode XdpTxSocket::mode() const {
  return mode_;
}

std::unique_ptr<IXdpTxBackend> make_af_xdp_tx_backend() {
  return std::unique_ptr<IXdpTxBackend>{new AfXdpTxBackend{}};
}

}  // namespace demo

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <span>

namespace demo {

inline constexpr std::size_t kXdpUmemFrameSizeBytes = 2048;
inline constexpr std::size_t kXdpUmemFrameCount = 4096;
inline constexpr std::size_t kXdpUmemHeadroomBytes = 0;
inline constexpr std::size_t kXdpFillRingSize = 2048;
inline constexpr std::size_t kXdpCompletionRingSize = 2048;
inline constexpr std::size_t kXdpTxRingSize = 2048;

struct XdpTxConfig {
  std::size_t umem_frame_size_bytes = kXdpUmemFrameSizeBytes;
  std::size_t umem_frame_count = kXdpUmemFrameCount;
  std::size_t umem_headroom_bytes = kXdpUmemHeadroomBytes;
  std::size_t fill_ring_size = kXdpFillRingSize;
  std::size_t completion_ring_size = kXdpCompletionRingSize;
  std::size_t tx_ring_size = kXdpTxRingSize;
  std::string ifname;
  std::uint32_t queue_id = 0;
  bool require_zero_copy = true;
};

enum class XdpTxMode {
  kZeroCopy,
  kCopy,
};

enum class XdpTxSubmitOutcome {
  kSubmitted,
  kTxRingExhausted,
  kNoFreeFrame,
  kClosed,
};

struct XdpTxCounters {
  std::size_t tx_backpressure = 0;
};

inline constexpr std::uint32_t kSubmitBatchThreshold = 32u;
inline constexpr std::uint32_t kFailurePollThreshold = 4u;

struct SubmitBatchState {
  std::uint32_t submits_since_poll = 0u;
  std::uint32_t consecutive_failures = 0u;
};

class IXdpTxBackend {
 public:
  virtual ~IXdpTxBackend() = default;

  virtual std::string open(const XdpTxConfig& config, XdpTxMode* mode) = 0;
  virtual void close() = 0;
  virtual XdpTxSubmitOutcome submit(std::span<const std::byte> packet) = 0;
  virtual void poll_completions() = 0;
  virtual std::string_view backend_name() const noexcept = 0;
  virtual bool is_real_backend() const noexcept = 0;
  virtual std::uint64_t submit_count() const noexcept = 0;
  virtual std::uint64_t poll_count() const noexcept = 0;
};

class XdpTxSocket;

struct XdpTxOpenResult {
  std::unique_ptr<XdpTxSocket> socket;
  std::string error;
};

class XdpTxSocket {
 public:
  static XdpTxOpenResult open(const XdpTxConfig& config, IXdpTxBackend& backend);
  ~XdpTxSocket();

  XdpTxSocket(const XdpTxSocket&) = delete;
  XdpTxSocket& operator=(const XdpTxSocket&) = delete;
  XdpTxSocket(XdpTxSocket&&) = delete;
  XdpTxSocket& operator=(XdpTxSocket&&) = delete;

  void close();
  XdpTxSubmitOutcome submit(std::span<const std::byte> packet);
  void poll_completions();

  const XdpTxConfig& config() const;
  const XdpTxCounters& counters() const;
  XdpTxMode mode() const;

 private:
  XdpTxSocket(XdpTxConfig config, XdpTxMode mode, IXdpTxBackend* backend);

  bool closed_ = false;
  XdpTxConfig config_;
  XdpTxMode mode_ = XdpTxMode::kZeroCopy;
  IXdpTxBackend* backend_;
  XdpTxCounters counters_;
};

[[nodiscard]] std::unique_ptr<IXdpTxBackend> make_af_xdp_tx_backend();
[[nodiscard]] bool should_poll_after_submit(SubmitBatchState& state,
                                            XdpTxSubmitOutcome outcome,
                                            std::uint32_t submit_batch_threshold =
                                                kSubmitBatchThreshold,
                                            std::uint32_t failure_poll_threshold =
                                                kFailurePollThreshold) noexcept;
[[nodiscard]] bool should_poll_at_burst_end(const SubmitBatchState& state) noexcept;
void note_poll_completed(SubmitBatchState& state) noexcept;

inline bool can_use_xdp_tx(const XdpTxConfig& config) {
  return config.umem_frame_size_bytes == kXdpUmemFrameSizeBytes &&
         config.umem_frame_count == kXdpUmemFrameCount &&
         config.umem_headroom_bytes == kXdpUmemHeadroomBytes &&
         config.fill_ring_size == kXdpFillRingSize &&
         config.completion_ring_size == kXdpCompletionRingSize &&
         config.tx_ring_size == kXdpTxRingSize;
}

}  // namespace demo

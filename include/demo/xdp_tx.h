#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace demo {

inline constexpr std::size_t kXdpUmemFrameSizeBytes = 2048;
inline constexpr std::size_t kXdpUmemFrameCount = 4096;
inline constexpr std::size_t kXdpUmemHeadroomBytes = 0;
inline constexpr std::size_t kXdpFillRingSize = 0;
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

class IXdpTxBackend {
 public:
  virtual ~IXdpTxBackend() = default;

  virtual std::string open(const XdpTxConfig& config, XdpTxMode* mode) = 0;
  virtual void close() = 0;
  virtual XdpTxSubmitOutcome submit() = 0;
  virtual void poll_completions() = 0;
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
  XdpTxSubmitOutcome submit();
  void poll_completions();

  const XdpTxConfig& config() const;
  const XdpTxCounters& counters() const;

 private:
  XdpTxSocket(XdpTxConfig config, IXdpTxBackend* backend);

  bool closed_ = false;
  XdpTxConfig config_;
  IXdpTxBackend* backend_;
  XdpTxCounters counters_;
};

inline bool can_use_xdp_tx(const XdpTxConfig& config) {
  return config.umem_frame_size_bytes == kXdpUmemFrameSizeBytes &&
         config.umem_frame_count == kXdpUmemFrameCount &&
         config.umem_headroom_bytes == kXdpUmemHeadroomBytes &&
         config.fill_ring_size == kXdpFillRingSize &&
         config.completion_ring_size == kXdpCompletionRingSize &&
         config.tx_ring_size == kXdpTxRingSize;
}

}  // namespace demo

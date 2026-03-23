#include "demo/xdp_tx.h"

#include <utility>

namespace demo {
namespace {

std::string unsupported_mode_error() {
  return "AF_XDP zero-copy is required, but the backend reported copy mode";
}

}  // namespace

XdpTxSocket::XdpTxSocket(XdpTxConfig config, IXdpTxBackend* backend)
    : config_(std::move(config)), backend_(backend) {}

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
    return {.socket = nullptr, .error = unsupported_mode_error()};
  }

  XdpTxOpenResult result;
  result.socket.reset(new XdpTxSocket(config, &backend));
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

XdpTxSubmitOutcome XdpTxSocket::submit() {
  if (closed_ || backend_ == nullptr) {
    return XdpTxSubmitOutcome::kClosed;
  }

  const auto outcome = backend_->submit();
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

}  // namespace demo

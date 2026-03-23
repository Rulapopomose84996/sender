#pragma once

namespace demo {

struct XdpTxConfig {
  int placeholder = 0;
};

inline bool can_use_xdp_tx(const XdpTxConfig& /*config*/) {
  return false;
}

}  // namespace demo

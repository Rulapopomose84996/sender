#pragma once

#include <string>

namespace demo {

struct RuntimeOptions {
  std::string ifname;
  std::string destination;
};

inline bool validate_runtime_options(const RuntimeOptions& options) {
  return !options.ifname.empty() && !options.destination.empty();
}

}  // namespace demo

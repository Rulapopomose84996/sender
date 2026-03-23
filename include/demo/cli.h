#pragma once

#include <string>

namespace demo {

struct RuntimeOptions {
  std::string ifname;
  std::string destination;
};

inline bool validate_runtime_options(const RuntimeOptions& /*options*/) {
  return false;
}

}  // namespace demo

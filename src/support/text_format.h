#pragma once

#include <string_view>

#include "support/app_error.h"

namespace radar_sender::support {

inline std::string_view toString(AppError error) {
  switch (error) {
    case AppError::kOk:
      return "ok";
    case AppError::kInvalidArgument:
      return "invalid_argument";
    case AppError::kOutOfRange:
      return "out_of_range";
    case AppError::kNotFound:
      return "not_found";
    case AppError::kParseError:
      return "parse_error";
    case AppError::kInternal:
      return "internal";
  }

  return "unknown";
}

}  // namespace radar_sender::support

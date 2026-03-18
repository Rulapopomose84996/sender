#pragma once

namespace radar_sender::support {

enum class AppError {
  kOk = 0,
  kInvalidArgument,
  kOutOfRange,
  kNotFound,
  kParseError,
  kInternal,
};

}  // namespace radar_sender::support

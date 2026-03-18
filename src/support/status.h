#pragma once

#include <string>
#include <utility>

#include "support/app_error.h"

namespace radar_sender::support {

class Status {
 public:
  Status() = default;

  [[nodiscard]] static Status Ok() {
    return {};
  }

  [[nodiscard]] static Status Error(AppError code, std::string message) {
    return Status(code, std::move(message));
  }

  [[nodiscard]] bool ok() const {
    return code_ == AppError::kOk;
  }

  [[nodiscard]] AppError code() const {
    return code_;
  }

  [[nodiscard]] const std::string& message() const {
    return message_;
  }

  explicit operator bool() const {
    return ok();
  }

 private:
  Status(AppError code, std::string message)
      : code_(code), message_(std::move(message)) {}

  AppError code_ = AppError::kOk;
  std::string message_;
};

}  // namespace radar_sender::support

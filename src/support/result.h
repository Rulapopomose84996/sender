#pragma once

#include <cassert>
#include <optional>
#include <utility>

#include "support/status.h"

namespace radar_sender::support {

template <typename T>
class Result {
 public:
  Result(T value)
      : value_(std::move(value)), status_(Status::Ok()) {}

  Result(Status status)
      : value_(std::nullopt), status_(std::move(status)) {
    assert(!status_.ok() && "Error result must carry a non-ok status");
  }

  [[nodiscard]] bool ok() const {
    return status_.ok();
  }

  [[nodiscard]] const Status& status() const {
    return status_;
  }

  [[nodiscard]] const T& value() const {
    assert(value_.has_value() && "Successful result must contain a value");
    return *value_;
  }

  [[nodiscard]] T& value() {
    assert(value_.has_value() && "Successful result must contain a value");
    return *value_;
  }

  explicit operator bool() const {
    return ok();
  }

 private:
  std::optional<T> value_;
  Status status_;
};

}  // namespace radar_sender::support

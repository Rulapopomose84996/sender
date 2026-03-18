#include <gtest/gtest.h>

#include "support/app_error.h"
#include "support/result.h"
#include "support/status.h"

namespace {

TEST(StatusTest, OkStatusReportsSuccess) {
  const auto status = radar_sender::support::Status::Ok();

  EXPECT_TRUE(status.ok());
  EXPECT_EQ(status.code(), radar_sender::support::AppError::kOk);
  EXPECT_TRUE(status.message().empty());
}

TEST(StatusTest, ErrorStatusPreservesCodeAndMessage) {
  const auto status = radar_sender::support::Status::Error(
      radar_sender::support::AppError::kInvalidArgument,
      "missing required field");

  EXPECT_FALSE(status.ok());
  EXPECT_EQ(status.code(), radar_sender::support::AppError::kInvalidArgument);
  EXPECT_EQ(status.message(), "missing required field");
}

TEST(ResultTest, SuccessResultPreservesValue) {
  const radar_sender::support::Result<int> result(42);

  ASSERT_TRUE(result.ok());
  EXPECT_EQ(result.value(), 42);
  EXPECT_TRUE(result.status().ok());
}

TEST(ResultTest, ErrorResultPreservesStatus) {
  const auto status = radar_sender::support::Status::Error(
      radar_sender::support::AppError::kOutOfRange,
      "length exceeds maximum");
  const radar_sender::support::Result<int> result(status);

  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.status().code(), radar_sender::support::AppError::kOutOfRange);
  EXPECT_EQ(result.status().message(), "length exceeds maximum");
}

}  // namespace

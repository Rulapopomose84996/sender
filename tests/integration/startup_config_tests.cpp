#include <filesystem>

#include <gtest/gtest.h>

#include "config/config_manager.h"

namespace {

std::filesystem::path sourceRoot() {
  return std::filesystem::path(RADAR_SENDER_SOURCE_DIR);
}

TEST(StartupConfigTest, LoadsSampleRuntimeConfigFromFile) {
  radar_sender::config::ConfigManager manager;
  const auto result =
      manager.loadFromFile(sourceRoot() / "configs" / "samples" / "minimal_runtime.toml");

  ASSERT_TRUE(result.ok()) << result.status().message();
  EXPECT_EQ(result.value().instances.size(), 1u);
  EXPECT_EQ(result.value().instances.front().name, "face0");
}

TEST(StartupConfigTest, RejectsUnknownFieldFromGoldenInvalidFile) {
  radar_sender::config::ConfigManager manager;
  const auto result =
      manager.loadFromFile(sourceRoot() / "tests" / "golden" / "configs" / "invalid_unknown_field.toml");

  ASSERT_FALSE(result.ok());
  EXPECT_EQ(result.status().code(), radar_sender::support::AppError::kInvalidArgument);
  EXPECT_NE(result.status().message().find("unknown"), std::string::npos);
}

}  // namespace

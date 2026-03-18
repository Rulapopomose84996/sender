#pragma once

#include <filesystem>
#include <string_view>

#include "config/config_types.h"
#include "support/result.h"

namespace radar_sender::config {

class ConfigManager {
 public:
  [[nodiscard]] support::Result<AppConfig> loadFromFile(const std::filesystem::path& path) const;
  [[nodiscard]] support::Result<AppConfig> loadFromString(std::string_view text) const;
};

}  // namespace radar_sender::config

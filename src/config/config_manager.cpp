#include "config/config_manager.h"

#include <fstream>
#include <sstream>
#include <string>

#include <toml++/toml.hpp>

#include "config/config_validation.h"
#include "support/status.h"

namespace radar_sender::config {

support::Result<AppConfig> ConfigManager::loadFromFile(const std::filesystem::path& path) const {
  std::ifstream input(path);
  if (!input.is_open()) {
    return support::Status::Error(
        support::AppError::kNotFound,
        "Failed to open config file: " + path.string());
  }

  std::ostringstream buffer;
  buffer << input.rdbuf();
  return loadFromString(buffer.str());
}

support::Result<AppConfig> ConfigManager::loadFromString(std::string_view text) const {
  try {
    const auto root = toml::parse(text);
    return validateAndBuildConfig(root);
  } catch (const toml::parse_error& error) {
    return support::Status::Error(
        support::AppError::kParseError,
        std::string("TOML parse error: ") + error.description().data());
  }
}

}  // namespace radar_sender::config

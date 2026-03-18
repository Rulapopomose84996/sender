#pragma once

#include <toml++/toml.hpp>

#include "config/config_types.h"
#include "support/result.h"

namespace radar_sender::config {

[[nodiscard]] support::Result<AppConfig> validateAndBuildConfig(const toml::table& root);

}  // namespace radar_sender::config

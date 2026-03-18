#pragma once

#include <cstdint>
#include <span>

#include "support/status.h"

namespace radar_sender::protocol {

enum class RawMode {
  kFixed,
  kCounter,
  kPrbs,
  kIqConstant,
  kIqSine,
};

class RawDataGenerator {
 public:
  [[nodiscard]] static support::Status fillFixed(
      std::uint8_t value,
      std::span<std::uint8_t> buffer);

  [[nodiscard]] static support::Status fillCounter16(
      std::uint16_t start_value,
      std::span<std::uint8_t> buffer);

  [[nodiscard]] static support::Status fillPrbs32(
      std::uint32_t seed,
      std::span<std::uint8_t> buffer);

  [[nodiscard]] static support::Status fillIqConstant(
      std::int16_t i_value,
      std::int16_t q_value,
      std::span<std::uint8_t> buffer);

  [[nodiscard]] static support::Status fillIqSine(
      std::int16_t amplitude,
      std::uint32_t phase_step,
      std::span<std::uint8_t> buffer);
};

}  // namespace radar_sender::protocol

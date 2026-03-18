#include "protocol/raw_data_generator.h"

#include <cmath>

#include "support/byte_writer.h"

namespace radar_sender::protocol {
namespace {

using support::AppError;
using support::Status;

Status makeTooSmallError() {
  return Status::Error(AppError::kOutOfRange, "buffer size is incompatible with raw generator mode");
}

std::uint32_t nextPrbs(std::uint32_t value) {
  const auto lsb = value & 1u;
  value >>= 1u;
  if (lsb != 0u) {
    value ^= 0xEDB88320u;
  }
  return value;
}

}  // namespace

support::Status RawDataGenerator::fillFixed(std::uint8_t value, std::span<std::uint8_t> buffer) {
  for (auto& byte : buffer) {
    byte = value;
  }
  return Status::Ok();
}

support::Status RawDataGenerator::fillCounter16(std::uint16_t start_value, std::span<std::uint8_t> buffer) {
  if ((buffer.size() % 2u) != 0u) {
    return makeTooSmallError();
  }

  std::uint16_t current = start_value;
  for (std::size_t offset = 0; offset < buffer.size(); offset += 2u) {
    if (!support::writeU16LE(buffer, offset, current)) {
      return makeTooSmallError();
    }
    ++current;
  }
  return Status::Ok();
}

support::Status RawDataGenerator::fillPrbs32(std::uint32_t seed, std::span<std::uint8_t> buffer) {
  std::uint32_t current = seed;
  for (std::size_t offset = 0; offset < buffer.size(); ++offset) {
    current = nextPrbs(current);
    buffer[offset] = static_cast<std::uint8_t>(current & 0xFFu);
  }
  return Status::Ok();
}

support::Status RawDataGenerator::fillIqConstant(
    std::int16_t i_value,
    std::int16_t q_value,
    std::span<std::uint8_t> buffer) {
  if ((buffer.size() % 4u) != 0u) {
    return makeTooSmallError();
  }

  for (std::size_t offset = 0; offset < buffer.size(); offset += 4u) {
    if (!support::writeU16LE(buffer, offset, static_cast<std::uint16_t>(i_value)) ||
        !support::writeU16LE(buffer, offset + 2u, static_cast<std::uint16_t>(q_value))) {
      return makeTooSmallError();
    }
  }
  return Status::Ok();
}

support::Status RawDataGenerator::fillIqSine(
    std::int16_t amplitude,
    std::uint32_t phase_step,
    std::span<std::uint8_t> buffer) {
  if ((buffer.size() % 4u) != 0u) {
    return makeTooSmallError();
  }

  double phase = 0.0;
  constexpr double kPi = 3.14159265358979323846;
  const double step = (static_cast<double>(phase_step) / 1024.0) * 2.0 * kPi;

  for (std::size_t offset = 0; offset < buffer.size(); offset += 4u) {
    const auto i_value = static_cast<std::int16_t>(std::lround(std::sin(phase) * amplitude));
    const auto q_value = static_cast<std::int16_t>(std::lround(std::cos(phase) * amplitude));
    if (!support::writeU16LE(buffer, offset, static_cast<std::uint16_t>(i_value)) ||
        !support::writeU16LE(buffer, offset + 2u, static_cast<std::uint16_t>(q_value))) {
      return makeTooSmallError();
    }
    phase += step;
  }
  return Status::Ok();
}

}  // namespace radar_sender::protocol

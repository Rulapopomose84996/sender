#include "reassembly_fixture.h"

#include <algorithm>
#include <cstdint>
#include <optional>

#include "demo/protocol.h"

namespace demo::test_support {

namespace {

constexpr std::size_t kDemoHeaderOffset = demo::kEthernetHeaderSizeBytes +
                                          demo::kIpv4HeaderSizeBytes +
                                          demo::kUdpHeaderSizeBytes;
constexpr std::size_t kPayloadOffset = kDemoHeaderOffset + demo::kDemoHeaderSizeBytes;

std::optional<std::uint16_t> expected_fragment_payload_bytes(
    std::uint32_t block_bytes, std::uint16_t frag_idx, std::uint16_t frag_count) {
  if (frag_count == 0u || frag_idx >= frag_count) {
    return std::nullopt;
  }

  const std::uint32_t non_tail_bytes =
      static_cast<std::uint32_t>(frag_count - 1u) * demo::kMaximumFragmentPayloadBytes;
  if (block_bytes < non_tail_bytes) {
    return std::nullopt;
  }

  const std::uint32_t tail_bytes = block_bytes - non_tail_bytes;
  if (tail_bytes == 0u || tail_bytes > demo::kMaximumFragmentPayloadBytes) {
    return std::nullopt;
  }

  if (frag_idx + 1u == frag_count) {
    return static_cast<std::uint16_t>(tail_bytes);
  }

  return static_cast<std::uint16_t>(demo::kMaximumFragmentPayloadBytes);
}

std::uint16_t read_u16_le(std::span<const std::byte> bytes, std::size_t offset) {
  return static_cast<std::uint16_t>(
      std::to_integer<std::uint8_t>(bytes[offset])) |
         static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(bytes[offset + 1]) << 8);
}

std::uint32_t read_u32_le(std::span<const std::byte> bytes, std::size_t offset) {
  return static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset])) |
         (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset + 1])) << 8) |
         (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset + 2])) << 16) |
         (static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(bytes[offset + 3])) << 24);
}

std::uint64_t read_u64_le(std::span<const std::byte> bytes, std::size_t offset) {
  std::uint64_t value = 0;
  for (std::size_t i = 0; i < 8; ++i) {
    value |= static_cast<std::uint64_t>(std::to_integer<std::uint8_t>(bytes[offset + i]))
             << (8u * i);
  }
  return value;
}

std::optional<DemoHeader> parse_demo_header(std::span<const std::byte> bytes) {
  if (bytes.size() < kPayloadOffset) {
    return std::nullopt;
  }

  DemoHeader header{};
  header.magic = read_u32_le(bytes, kDemoHeaderOffset + 0);
  header.version = read_u16_le(bytes, kDemoHeaderOffset + 4);
  header.flags = read_u16_le(bytes, kDemoHeaderOffset + 6);
  header.stream_id = read_u32_le(bytes, kDemoHeaderOffset + 8);
  header.block_id = read_u64_le(bytes, kDemoHeaderOffset + 12);
  header.block_bytes = read_u32_le(bytes, kDemoHeaderOffset + 20);
  header.frag_idx = read_u16_le(bytes, kDemoHeaderOffset + 24);
  header.frag_count = read_u16_le(bytes, kDemoHeaderOffset + 26);
  header.frag_payload_bytes = read_u16_le(bytes, kDemoHeaderOffset + 28);
  header.reserved = read_u16_le(bytes, kDemoHeaderOffset + 30);

  const auto expected_size = kPayloadOffset + header.frag_payload_bytes;
  if (bytes.size() != expected_size) {
    return std::nullopt;
  }

  return header;
}

}  // namespace

bool FragmentReassemblyFixture::append_packet(const demo::SerializedPacket& packet) {
  const auto header = parse_demo_header(packet.bytes);
  if (!header.has_value()) {
    return false;
  }

  const DemoHeader& fragment = *header;
  if (fragment.magic != kDemoHeaderMagic || fragment.version != kDemoHeaderVersion ||
      fragment.reserved != kDemoHeaderReserved) {
    return false;
  }
  if (fragment.frag_count == 0u || fragment.frag_idx >= fragment.frag_count) {
    return false;
  }
  if (fragment.flags != fragment_flags(fragment.frag_idx, fragment.frag_count)) {
    return false;
  }

  const auto expected_payload_bytes = expected_fragment_payload_bytes(
      fragment.block_bytes, fragment.frag_idx, fragment.frag_count);
  if (!expected_payload_bytes.has_value() ||
      fragment.frag_payload_bytes != *expected_payload_bytes) {
    return false;
  }

  if (!state_.has_value()) {
    state_ = State{
        .stream_id = fragment.stream_id,
        .block_id = fragment.block_id,
        .block_bytes = fragment.block_bytes,
        .frag_count = fragment.frag_count,
    };
    received_.assign(fragment.frag_count, false);
    assembled_.assign(fragment.block_bytes, std::byte{0});
  } else if (state_->stream_id != fragment.stream_id ||
             state_->block_id != fragment.block_id ||
             state_->block_bytes != fragment.block_bytes ||
             state_->frag_count != fragment.frag_count) {
    return false;
  }

  if (fragment.frag_idx >= received_.size()) {
    return false;
  }
  if (received_[fragment.frag_idx]) {
    return false;
  }

  const std::size_t payload_offset =
      static_cast<std::size_t>(fragment.frag_idx) * kMaximumFragmentPayloadBytes;
  const std::size_t payload_end =
      payload_offset + static_cast<std::size_t>(fragment.frag_payload_bytes);
  if (payload_end > assembled_.size()) {
    return false;
  }

  std::copy(packet.bytes.begin() + static_cast<std::ptrdiff_t>(kPayloadOffset),
            packet.bytes.end(),
            assembled_.begin() + static_cast<std::ptrdiff_t>(payload_offset));
  received_[fragment.frag_idx] = true;
  ++received_count_;
  return true;
}

std::optional<std::vector<std::byte>> FragmentReassemblyFixture::finish() const {
  if (!state_.has_value() || received_count_ != received_.size()) {
    return std::nullopt;
  }

  return assembled_;
}

}  // namespace demo::test_support

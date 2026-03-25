#pragma once

#include <cstddef>
#include <cstdint>
#include <array>
#include <span>
#include <vector>

#include "demo/protocol.h"

namespace demo {

inline constexpr std::size_t kEthernetHeaderSizeBytes = 14;
inline constexpr std::size_t kIpv4HeaderSizeBytes = 20;
inline constexpr std::size_t kUdpHeaderSizeBytes = 8;
inline constexpr std::size_t kDemoHeaderSizeBytes = 32;

struct LinkConfig {
  std::array<std::uint8_t, 6> src_mac{};
  std::array<std::uint8_t, 6> dst_mac{};
  std::array<std::uint8_t, 4> src_ip{};
  std::array<std::uint8_t, 4> dst_ip{};
  std::uint16_t src_port = 0;
  std::uint16_t dst_port = 0;
};

struct SerializedPacket {
  std::vector<std::byte> bytes;
  std::uint16_t ipv4_total_length = 0;
  std::uint16_t udp_length = 0;
};

struct PacketWriteResult {
  std::size_t frame_length = 0;
  std::uint16_t ipv4_total_length = 0;
  std::uint16_t udp_length = 0;
};

struct PacketTemplate {
  std::array<std::byte, 1514u> bytes{};
  std::uint32_t stream_id = 0;
  std::uint32_t block_bytes = 0;
  std::uint16_t frag_count = 0;
};

[[nodiscard]] std::uint16_t ipv4_checksum(std::span<const std::byte> header);

[[nodiscard]] SerializedPacket build_packet(const LinkConfig& link,
                                            const DemoHeader& demo_header,
                                            std::span<const std::byte> payload);

[[nodiscard]] PacketWriteResult build_packet_inplace(std::span<std::byte> storage,
                                                     const LinkConfig& link,
                                                     const DemoHeader& demo_header,
                                                     std::span<const std::byte> payload);

[[nodiscard]] PacketTemplate make_packet_template(const LinkConfig& link,
                                                  const DemoHeader& demo_header);

[[nodiscard]] PacketWriteResult build_packet_from_template(PacketTemplate& packet_template,
                                                           const DemoHeader& demo_header,
                                                           std::span<const std::byte> payload);

}  // namespace demo

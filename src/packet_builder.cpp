#include "demo/packet_builder.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace demo {

namespace {

constexpr std::size_t kEthernetTypeOffset = 12;
constexpr std::size_t kIpv4Offset = kEthernetHeaderSizeBytes;
constexpr std::size_t kUdpOffset = kIpv4Offset + kIpv4HeaderSizeBytes;
constexpr std::size_t kDemoHeaderOffset = kUdpOffset + kUdpHeaderSizeBytes;

template <typename Buffer>
void write_u16_be(Buffer& bytes, std::size_t offset,
                  std::uint16_t value) {
  bytes[offset] = static_cast<std::byte>((value >> 8) & 0xffu);
  bytes[offset + 1] = static_cast<std::byte>(value & 0xffu);
}

template <typename Buffer>
void write_u16_le(Buffer& bytes, std::size_t offset,
                  std::uint16_t value) {
  bytes[offset] = static_cast<std::byte>(value & 0xffu);
  bytes[offset + 1] = static_cast<std::byte>((value >> 8) & 0xffu);
}

template <typename Buffer>
void write_u32_le(Buffer& bytes, std::size_t offset,
                  std::uint32_t value) {
  bytes[offset] = static_cast<std::byte>(value & 0xffu);
  bytes[offset + 1] = static_cast<std::byte>((value >> 8) & 0xffu);
  bytes[offset + 2] = static_cast<std::byte>((value >> 16) & 0xffu);
  bytes[offset + 3] = static_cast<std::byte>((value >> 24) & 0xffu);
}

template <typename Buffer>
void write_u64_le(Buffer& bytes, std::size_t offset,
                  std::uint64_t value) {
  for (std::size_t i = 0; i < 8; ++i) {
    bytes[offset + i] = static_cast<std::byte>((value >> (8u * i)) & 0xffu);
  }
}

template <typename Buffer>
void write_octets(Buffer& bytes, std::size_t offset,
                  const std::array<std::uint8_t, 6>& mac) {
  for (std::size_t i = 0; i < mac.size(); ++i) {
    bytes[offset + i] = static_cast<std::byte>(mac[i]);
  }
}

template <typename Buffer>
void write_octets(Buffer& bytes, std::size_t offset,
                  const std::array<std::uint8_t, 4>& ip) {
  for (std::size_t i = 0; i < ip.size(); ++i) {
    bytes[offset + i] = static_cast<std::byte>(ip[i]);
  }
}

template <typename Buffer>
void append_demo_header(Buffer& bytes,
                        const DemoHeader& demo_header) {
  write_u32_le(bytes, kDemoHeaderOffset + 0, demo_header.magic);
  write_u16_le(bytes, kDemoHeaderOffset + 4, demo_header.version);
  write_u16_le(bytes, kDemoHeaderOffset + 6, demo_header.flags);
  write_u32_le(bytes, kDemoHeaderOffset + 8, demo_header.stream_id);
  write_u64_le(bytes, kDemoHeaderOffset + 12, demo_header.block_id);
  write_u32_le(bytes, kDemoHeaderOffset + 20, demo_header.block_bytes);
  write_u16_le(bytes, kDemoHeaderOffset + 24, demo_header.frag_idx);
  write_u16_le(bytes, kDemoHeaderOffset + 26, demo_header.frag_count);
  write_u16_le(bytes, kDemoHeaderOffset + 28, demo_header.frag_payload_bytes);
  write_u16_le(bytes, kDemoHeaderOffset + 30, demo_header.reserved);
}

}  // namespace

std::uint16_t ipv4_checksum(std::span<const std::byte> header) {
  std::uint32_t sum = 0u;
  const auto* data = header.data();
  const std::size_t size = header.size();

  for (std::size_t i = 0; i + 1 < size; i += 2) {
    const std::uint16_t word =
        (static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(data[i]))
         << 8) |
        static_cast<std::uint16_t>(std::to_integer<std::uint8_t>(data[i + 1]));
    sum += word;
    sum = (sum & 0xffffu) + (sum >> 16);
  }

  if ((size % 2u) != 0u) {
    sum += static_cast<std::uint16_t>(
        std::to_integer<std::uint8_t>(data[size - 1]) << 8);
    sum = (sum & 0xffffu) + (sum >> 16);
  }

  return static_cast<std::uint16_t>(~sum);
}

SerializedPacket build_packet(const LinkConfig& link,
                              const DemoHeader& demo_header,
                              std::span<const std::byte> payload) {
  SerializedPacket packet{};
  packet.bytes.resize(1514u);
  const auto written = build_packet_inplace(packet.bytes, link, demo_header, payload);
  packet.bytes.resize(written.frame_length);
  packet.ipv4_total_length = written.ipv4_total_length;
  packet.udp_length = written.udp_length;
  return packet;
}

PacketWriteResult build_packet_inplace(std::span<std::byte> storage,
                                       const LinkConfig& link,
                                       const DemoHeader& demo_header,
                                       std::span<const std::byte> payload) {
  const std::size_t payload_size = payload.size();
  const std::size_t udp_length_wide =
      kUdpHeaderSizeBytes + kDemoHeaderSizeBytes + payload_size;
  const std::size_t ipv4_total_length_wide =
      kIpv4HeaderSizeBytes + udp_length_wide;
  const std::size_t frame_length_wide =
      kEthernetHeaderSizeBytes + ipv4_total_length_wide;

  if (demo_header.frag_payload_bytes != payload_size) {
    throw std::invalid_argument(
        "DemoHeader.frag_payload_bytes must match payload size");
  }

  if (ipv4_total_length_wide > 1500u) {
    throw std::invalid_argument("IPv4 packet exceeds MTU 1500");
  }

  if (storage.size() < frame_length_wide) {
    throw std::invalid_argument("packet storage is too small");
  }

  const auto udp_length = static_cast<std::uint16_t>(udp_length_wide);
  const auto ipv4_total_length =
      static_cast<std::uint16_t>(ipv4_total_length_wide);

  write_octets(storage, 0, link.dst_mac);
  write_octets(storage, 6, link.src_mac);
  storage[kEthernetTypeOffset + 0] = static_cast<std::byte>(0x08u);
  storage[kEthernetTypeOffset + 1] = static_cast<std::byte>(0x00u);

  storage[kIpv4Offset + 0] = static_cast<std::byte>(0x45u);
  storage[kIpv4Offset + 1] = static_cast<std::byte>(0x00u);
  write_u16_be(storage, kIpv4Offset + 2, ipv4_total_length);
  write_u16_be(storage, kIpv4Offset + 4, 0u);
  write_u16_be(storage, kIpv4Offset + 6, 0u);
  storage[kIpv4Offset + 8] = static_cast<std::byte>(64u);
  storage[kIpv4Offset + 9] = static_cast<std::byte>(17u);
  storage[kIpv4Offset + 10] = static_cast<std::byte>(0u);
  storage[kIpv4Offset + 11] = static_cast<std::byte>(0u);
  write_octets(storage, kIpv4Offset + 12, link.src_ip);
  write_octets(storage, kIpv4Offset + 16, link.dst_ip);

  const auto checksum = ipv4_checksum(
      std::span<const std::byte>{storage.data() + kIpv4Offset, kIpv4HeaderSizeBytes});
  write_u16_be(storage, kIpv4Offset + 10, checksum);

  write_u16_be(storage, kUdpOffset + 0, link.src_port);
  write_u16_be(storage, kUdpOffset + 2, link.dst_port);
  write_u16_be(storage, kUdpOffset + 4, udp_length);
  write_u16_be(storage, kUdpOffset + 6, 0u);

  append_demo_header(storage, demo_header);
  std::copy(payload.begin(),
            payload.end(),
            storage.begin() + static_cast<std::ptrdiff_t>(kDemoHeaderOffset + kDemoHeaderSizeBytes));

  return PacketWriteResult{
      .frame_length = frame_length_wide,
      .ipv4_total_length = ipv4_total_length,
      .udp_length = udp_length,
  };
}

PacketTemplate make_packet_template(const LinkConfig& link,
                                    const DemoHeader& demo_header) {
  PacketTemplate packet_template{};
  packet_template.stream_id = demo_header.stream_id;
  packet_template.block_bytes = demo_header.block_bytes;
  packet_template.frag_count = demo_header.frag_count;

  auto& bytes = packet_template.bytes;
  write_octets(bytes, 0, link.dst_mac);
  write_octets(bytes, 6, link.src_mac);
  bytes[kEthernetTypeOffset + 0] = static_cast<std::byte>(0x08u);
  bytes[kEthernetTypeOffset + 1] = static_cast<std::byte>(0x00u);

  bytes[kIpv4Offset + 0] = static_cast<std::byte>(0x45u);
  bytes[kIpv4Offset + 1] = static_cast<std::byte>(0x00u);
  write_u16_be(bytes, kIpv4Offset + 4, 0u);
  write_u16_be(bytes, kIpv4Offset + 6, 0u);
  bytes[kIpv4Offset + 8] = static_cast<std::byte>(64u);
  bytes[kIpv4Offset + 9] = static_cast<std::byte>(17u);
  bytes[kIpv4Offset + 10] = static_cast<std::byte>(0u);
  bytes[kIpv4Offset + 11] = static_cast<std::byte>(0u);
  write_octets(bytes, kIpv4Offset + 12, link.src_ip);
  write_octets(bytes, kIpv4Offset + 16, link.dst_ip);

  write_u16_be(bytes, kUdpOffset + 0, link.src_port);
  write_u16_be(bytes, kUdpOffset + 2, link.dst_port);
  write_u16_be(bytes, kUdpOffset + 6, 0u);

  write_u32_le(bytes, kDemoHeaderOffset + 0, demo_header.magic);
  write_u16_le(bytes, kDemoHeaderOffset + 4, demo_header.version);
  write_u32_le(bytes, kDemoHeaderOffset + 8, demo_header.stream_id);
  write_u32_le(bytes, kDemoHeaderOffset + 20, demo_header.block_bytes);
  write_u16_le(bytes, kDemoHeaderOffset + 26, demo_header.frag_count);
  write_u16_le(bytes, kDemoHeaderOffset + 30, demo_header.reserved);

  return packet_template;
}

PacketWriteResult build_packet_from_template(PacketTemplate& packet_template,
                                             const DemoHeader& demo_header,
                                             std::span<const std::byte> payload) {
  if (demo_header.stream_id != packet_template.stream_id ||
      demo_header.block_bytes != packet_template.block_bytes ||
      demo_header.frag_count != packet_template.frag_count) {
    throw std::invalid_argument("template invariant fields do not match DemoHeader");
  }

  const std::size_t payload_size = payload.size();
  const std::size_t udp_length_wide =
      kUdpHeaderSizeBytes + kDemoHeaderSizeBytes + payload_size;
  const std::size_t ipv4_total_length_wide =
      kIpv4HeaderSizeBytes + udp_length_wide;
  const std::size_t frame_length_wide =
      kEthernetHeaderSizeBytes + ipv4_total_length_wide;

  if (demo_header.frag_payload_bytes != payload_size) {
    throw std::invalid_argument(
        "DemoHeader.frag_payload_bytes must match payload size");
  }

  if (ipv4_total_length_wide > 1500u) {
    throw std::invalid_argument("IPv4 packet exceeds MTU 1500");
  }

  auto& bytes = packet_template.bytes;
  const auto udp_length = static_cast<std::uint16_t>(udp_length_wide);
  const auto ipv4_total_length =
      static_cast<std::uint16_t>(ipv4_total_length_wide);

  write_u16_be(bytes, kIpv4Offset + 2, ipv4_total_length);
  bytes[kIpv4Offset + 10] = static_cast<std::byte>(0u);
  bytes[kIpv4Offset + 11] = static_cast<std::byte>(0u);
  const auto checksum =
      ipv4_checksum(std::span<const std::byte>{bytes.data() + kIpv4Offset, kIpv4HeaderSizeBytes});
  write_u16_be(bytes, kIpv4Offset + 10, checksum);

  write_u16_be(bytes, kUdpOffset + 4, udp_length);

  write_u16_le(bytes, kDemoHeaderOffset + 6, demo_header.flags);
  write_u64_le(bytes, kDemoHeaderOffset + 12, demo_header.block_id);
  write_u16_le(bytes, kDemoHeaderOffset + 24, demo_header.frag_idx);
  write_u16_le(bytes, kDemoHeaderOffset + 28, demo_header.frag_payload_bytes);

  std::copy(payload.begin(),
            payload.end(),
            bytes.begin() + static_cast<std::ptrdiff_t>(kDemoHeaderOffset + kDemoHeaderSizeBytes));

  return PacketWriteResult{
      .frame_length = frame_length_wide,
      .ipv4_total_length = ipv4_total_length,
      .udp_length = udp_length,
  };
}

}  // namespace demo

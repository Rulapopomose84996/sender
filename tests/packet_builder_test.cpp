#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "demo/packet_builder.h"

namespace {

demo::LinkConfig MakeLinkConfig() {
  return demo::LinkConfig{
      .src_mac = {0x02u, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u},
      .dst_mac = {0x02u, 0x00u, 0x00u, 0x00u, 0x00u, 0x02u},
      .src_ip = {192u, 0u, 2u, 1u},
      .dst_ip = {198u, 51u, 100u, 2u},
      .src_port = 4000u,
      .dst_port = 5000u,
  };
}

demo::DemoHeader MakeDemoHeader(std::uint16_t frag_count,
                                std::uint16_t frag_payload_bytes) {
  demo::DemoHeader header{};
  header.flags = demo::fragment_flags(0u, frag_count);
  header.stream_id = 0x11223344u;
  header.block_id = 0x0102030405060708ull;
  header.block_bytes = static_cast<std::uint32_t>(frag_payload_bytes);
  header.frag_idx = 0u;
  header.frag_count = frag_count;
  header.frag_payload_bytes = frag_payload_bytes;
  return header;
}

demo::DemoHeader MakeMismatchedDemoHeader(std::uint16_t frag_payload_bytes) {
  auto header = MakeDemoHeader(1u, frag_payload_bytes);
  header.frag_payload_bytes = static_cast<std::uint16_t>(frag_payload_bytes + 1u);
  return header;
}

std::array<std::byte, demo::kIpv4HeaderSizeBytes> ExtractIpv4Header(
    const demo::SerializedPacket& packet) {
  std::array<std::byte, demo::kIpv4HeaderSizeBytes> header{};
  std::copy_n(packet.bytes.begin() + demo::kEthernetHeaderSizeBytes,
              header.size(),
              header.begin());
  return header;
}

}  // namespace

TEST(PacketBuilderTest, SerializesFullHeadersWithNoPayload) {
  const auto packet = demo::build_packet(MakeLinkConfig(),
                                         MakeDemoHeader(1u, 0u),
                                         std::span<const std::byte>{});

  EXPECT_EQ(packet.bytes.size(),
            demo::kEthernetHeaderSizeBytes + demo::kIpv4HeaderSizeBytes +
                demo::kUdpHeaderSizeBytes + demo::kDemoHeaderSizeBytes);
  EXPECT_EQ(packet.ipv4_total_length,
            demo::kIpv4HeaderSizeBytes + demo::kUdpHeaderSizeBytes +
                demo::kDemoHeaderSizeBytes);
}

TEST(PacketBuilderTest, Ipv4ChecksumMatchesComputedValue) {
  const auto packet = demo::build_packet(MakeLinkConfig(),
                                         MakeDemoHeader(1u, 0u),
                                         std::span<const std::byte>{});

  auto ipv4_header = ExtractIpv4Header(packet);
  const auto serialized_checksum =
      static_cast<std::uint16_t>((std::to_integer<std::uint8_t>(ipv4_header[10])
                                  << 8) |
                                 std::to_integer<std::uint8_t>(ipv4_header[11]));
  ipv4_header[10] = std::byte{0};
  ipv4_header[11] = std::byte{0};

  EXPECT_EQ(demo::ipv4_checksum(ipv4_header), serialized_checksum);
}

TEST(PacketBuilderTest, UdpChecksumIsAlwaysZero) {
  const auto packet = demo::build_packet(MakeLinkConfig(),
                                         MakeDemoHeader(1u, 0u),
                                         std::span<const std::byte>{});

  const std::size_t udp_offset =
      demo::kEthernetHeaderSizeBytes + demo::kIpv4HeaderSizeBytes;
  EXPECT_EQ(std::to_integer<std::uint8_t>(packet.bytes[udp_offset + 6]), 0u);
  EXPECT_EQ(std::to_integer<std::uint8_t>(packet.bytes[udp_offset + 7]), 0u);
}

TEST(PacketBuilderTest, MaxFragmentLengthStaysWithinIpv4Mtu) {
  std::vector<std::byte> payload(1440u, std::byte{0xA5});
  const auto packet = demo::build_packet(MakeLinkConfig(),
                                         MakeDemoHeader(1u, 1440u),
                                         payload);

  EXPECT_LE(packet.ipv4_total_length, 1500u);
  EXPECT_EQ(packet.ipv4_total_length, 1500u);
  EXPECT_EQ(packet.bytes.size(), 1514u);
}

TEST(PacketBuilderTest, RejectsOversizedPayload) {
  std::vector<std::byte> payload(1441u, std::byte{0xA5});

  EXPECT_THROW(
      static_cast<void>(demo::build_packet(MakeLinkConfig(),
                                           MakeDemoHeader(1u, 1441u),
                                           payload)),
      std::invalid_argument);
}

TEST(PacketBuilderTest, RejectsMismatchedDemoHeaderPayloadLength) {
  std::vector<std::byte> payload(4u, std::byte{0xde});

  EXPECT_THROW(
      static_cast<void>(demo::build_packet(MakeLinkConfig(),
                                           MakeMismatchedDemoHeader(4u),
                                           payload)),
      std::invalid_argument);
}

TEST(PacketBuilderTest, KnownFragmentMatchesGoldenBytes) {
  std::vector<std::byte> payload = {std::byte{0xde}, std::byte{0xad},
                                    std::byte{0xbe}, std::byte{0xef}};
  const auto packet = demo::build_packet(MakeLinkConfig(),
                                         MakeDemoHeader(1u, 4u),
                                         payload);

  const std::vector<std::byte> expected = {
      std::byte{0x02}, std::byte{0x00}, std::byte{0x00}, std::byte{0x00},
      std::byte{0x00}, std::byte{0x02}, std::byte{0x02}, std::byte{0x00},
      std::byte{0x00}, std::byte{0x00}, std::byte{0x00}, std::byte{0x01},
      std::byte{0x08}, std::byte{0x00}, std::byte{0x45}, std::byte{0x00},
      std::byte{0x00}, std::byte{0x40}, std::byte{0x00}, std::byte{0x00},
      std::byte{0x00}, std::byte{0x00}, std::byte{0x40}, std::byte{0x11},
      std::byte{0x8e}, std::byte{0x76}, std::byte{0xc0}, std::byte{0x00},
      std::byte{0x02}, std::byte{0x01}, std::byte{0xc6}, std::byte{0x33},
      std::byte{0x64}, std::byte{0x02}, std::byte{0x0f}, std::byte{0xa0},
      std::byte{0x13}, std::byte{0x88}, std::byte{0x00}, std::byte{0x2c},
      std::byte{0x00}, std::byte{0x00}, std::byte{0x54}, std::byte{0x50},
      std::byte{0x44}, std::byte{0x58}, std::byte{0x01}, std::byte{0x00},
      std::byte{0x03}, std::byte{0x00}, std::byte{0x44}, std::byte{0x33},
      std::byte{0x22}, std::byte{0x11}, std::byte{0x08}, std::byte{0x07},
      std::byte{0x06}, std::byte{0x05}, std::byte{0x04}, std::byte{0x03},
      std::byte{0x02}, std::byte{0x01}, std::byte{0x04}, std::byte{0x00},
      std::byte{0x00}, std::byte{0x00}, std::byte{0x00}, std::byte{0x00},
      std::byte{0x01}, std::byte{0x00}, std::byte{0x04}, std::byte{0x00},
      std::byte{0x00}, std::byte{0x00}, std::byte{0xde}, std::byte{0xad},
      std::byte{0xbe}, std::byte{0xef}};

  EXPECT_EQ(packet.bytes, expected);
}

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <chrono>
#include <span>
#include <vector>

#include "demo/cli.h"
#include "demo/packet_builder.h"
#include "demo/stats.h"

namespace {

constexpr std::size_t kWireOverheadBytes = 4u + 8u + 12u;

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

demo::SerializedPacket MakePacket(std::uint16_t frag_payload_bytes,
                                  std::span<const std::byte> payload) {
  return demo::build_packet(MakeLinkConfig(),
                            MakeDemoHeader(1u, frag_payload_bytes),
                            payload);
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

TEST(PacketBuilderTest, TargetGbpsBurstIntervalUsesActualBurstWireBytes) {
  std::vector<std::byte> full_payload(1440u, std::byte{0xa5});
  std::vector<std::byte> tail_payload(320u, std::byte{0x5a});

  const auto full_packet = MakePacket(1440u, full_payload);
  const auto tail_packet = MakePacket(320u, tail_payload);

  demo::BurstAccounting burst{};
  burst.observe_wire_bytes(full_packet.bytes.size() + kWireOverheadBytes);
  burst.observe_wire_bytes(tail_packet.bytes.size() + kWireOverheadBytes);

  demo::RuntimeOptions options{};
  options.target_gbps = 8.0;

  const auto expected_full_wire_bytes =
      demo::kFragmentWireBytesOverhead + full_payload.size();
  const auto expected_tail_wire_bytes =
      demo::kFragmentWireBytesOverhead + tail_payload.size();
  const auto expected_wire_bytes =
      expected_full_wire_bytes + expected_tail_wire_bytes;

  EXPECT_EQ(burst.packet_count, 2u);
  EXPECT_EQ(burst.wire_bytes, expected_wire_bytes);
  EXPECT_EQ(demo::target_interval_for_burst(options, burst),
            std::chrono::nanoseconds{
                static_cast<std::chrono::nanoseconds::rep>(expected_wire_bytes)});
}

TEST(PacketBuilderTest, MixedFullAndTailFragmentBurstAccounting) {
  std::vector<std::byte> full_payload(1440u, std::byte{0xa5});
  std::vector<std::byte> tail_payload(320u, std::byte{0x5a});

  demo::BurstAccounting burst{};
  for (std::size_t i = 0; i < 31u; ++i) {
    const auto packet = MakePacket(1440u, full_payload);
    burst.observe_wire_bytes(packet.bytes.size() + kWireOverheadBytes);
  }

  const auto tail_packet = MakePacket(320u, tail_payload);
  burst.observe_wire_bytes(tail_packet.bytes.size() + kWireOverheadBytes);

  const auto expected_full_wire_bytes =
      demo::kFragmentWireBytesOverhead + full_payload.size();
  const auto expected_tail_wire_bytes =
      demo::kFragmentWireBytesOverhead + tail_payload.size();
  const auto expected_wire_bytes =
      31u * expected_full_wire_bytes + expected_tail_wire_bytes;

  EXPECT_EQ(burst.packet_count, 32u);
  EXPECT_EQ(burst.wire_bytes, expected_wire_bytes);
}

TEST(PacketBuilderTest, BuildPacketInplaceMatchesSerializedPacketBytes) {
  std::vector<std::byte> payload(1440u, std::byte{0xa5});
  const auto expected = demo::build_packet(MakeLinkConfig(),
                                           MakeDemoHeader(1u, 1440u),
                                           payload);

  std::array<std::byte, 1514u> storage{};
  const auto actual = demo::build_packet_inplace(storage,
                                                 MakeLinkConfig(),
                                                 MakeDemoHeader(1u, 1440u),
                                                 payload);

  ASSERT_EQ(actual.frame_length, expected.bytes.size());
  EXPECT_EQ(actual.ipv4_total_length, expected.ipv4_total_length);
  EXPECT_EQ(actual.udp_length, expected.udp_length);
  EXPECT_TRUE(std::equal(storage.begin(),
                         storage.begin() + static_cast<std::ptrdiff_t>(actual.frame_length),
                         expected.bytes.begin(),
                         expected.bytes.end()));
}

TEST(PacketBuilderTest, BuildPacketInplaceRejectsTooSmallBuffer) {
  std::vector<std::byte> payload(1440u, std::byte{0xa5});
  std::array<std::byte, 100u> storage{};

  EXPECT_THROW(
      static_cast<void>(demo::build_packet_inplace(storage,
                                                   MakeLinkConfig(),
                                                   MakeDemoHeader(1u, 1440u),
                                                   payload)),
      std::invalid_argument);
}

TEST(PacketBuilderTest, PacketTemplateMatchesSerializedPacketAcrossFragments) {
  auto base_header = MakeDemoHeader(3u, 1440u);
  base_header.block_bytes = 3200u;
  const auto packet_template = demo::make_packet_template(MakeLinkConfig(), base_header);

  auto first_header = base_header;
  first_header.flags = demo::fragment_flags(0u, 3u);
  first_header.frag_idx = 0u;
  first_header.frag_payload_bytes = 1440u;
  std::vector<std::byte> first_payload(1440u, std::byte{0xa5});

  auto last_header = base_header;
  last_header.flags = demo::fragment_flags(2u, 3u);
  last_header.frag_idx = 2u;
  last_header.frag_payload_bytes = 320u;
  std::vector<std::byte> last_payload(320u, std::byte{0x5a});

  auto first_template = packet_template;
  const auto first_actual =
      demo::build_packet_from_template(first_template, first_header, first_payload);
  const auto first_expected =
      demo::build_packet(MakeLinkConfig(), first_header, first_payload);

  ASSERT_EQ(first_actual.frame_length, first_expected.bytes.size());
  EXPECT_TRUE(std::equal(first_template.bytes.begin(),
                         first_template.bytes.begin() +
                             static_cast<std::ptrdiff_t>(first_actual.frame_length),
                         first_expected.bytes.begin(),
                         first_expected.bytes.end()));

  auto last_template = packet_template;
  const auto last_actual =
      demo::build_packet_from_template(last_template, last_header, last_payload);
  const auto last_expected =
      demo::build_packet(MakeLinkConfig(), last_header, last_payload);

  ASSERT_EQ(last_actual.frame_length, last_expected.bytes.size());
  EXPECT_TRUE(std::equal(last_template.bytes.begin(),
                         last_template.bytes.begin() +
                             static_cast<std::ptrdiff_t>(last_actual.frame_length),
                         last_expected.bytes.begin(),
                         last_expected.bytes.end()));
}

TEST(PacketBuilderTest, PacketTemplateRejectsMismatchedInvariantFields) {
  auto base_header = MakeDemoHeader(3u, 1440u);
  base_header.block_bytes = 3200u;
  auto packet_template = demo::make_packet_template(MakeLinkConfig(), base_header);

  auto mismatched_header = base_header;
  mismatched_header.frag_count = 4u;
  mismatched_header.frag_payload_bytes = 1440u;
  std::vector<std::byte> payload(1440u, std::byte{0xa5});

  EXPECT_THROW(static_cast<void>(
                   demo::build_packet_from_template(packet_template, mismatched_header, payload)),
               std::invalid_argument);
}

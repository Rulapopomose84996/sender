#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

#include "demo/cli.h"

namespace {

std::vector<std::string> MakeValidArgsWithoutRateTarget() {
  return {
      "demo_sender",
      "--ifname", "eth0",
      "--queue-id", "3",
      "--src-mac", "02:00:00:00:00:01",
      "--dst-mac", "02:00:00:00:00:02",
      "--src-ip", "192.0.2.1",
      "--dst-ip", "198.51.100.2",
      "--src-port", "4000",
      "--dst-port", "5000",
      "--block-bytes", "4096",
      "--blocks-per-burst", "1",
      "--burst-size", "8",
      "--cpu", "2",
      "--duration-sec", "30",
      "--stats-interval-ms", "1000",
      "--pattern", "counter",
  };
}

std::vector<char*> ToArgv(std::vector<std::string>& args) {
  std::vector<char*> argv;
  argv.reserve(args.size());
  for (auto& arg : args) {
    argv.push_back(arg.data());
  }
  return argv;
}

void RemoveOptionAndValue(std::vector<std::string>& args, const std::string& option) {
  auto it = std::find(args.begin(), args.end(), option);
  ASSERT_NE(it, args.end());
  it = args.erase(it);
  ASSERT_NE(it, args.end());
  args.erase(it);
}

void SetOptionValue(std::vector<std::string>& args,
                    const std::string& option,
                    const std::string& value) {
  auto it = std::find(args.begin(), args.end(), option);
  ASSERT_NE(it, args.end());
  ++it;
  ASSERT_NE(it, args.end());
  *it = value;
}

}  // namespace

TEST(CliTest, RejectsMissingRequiredOptions) {
  const std::initializer_list<const char*> required_options = {
      "--ifname",
      "--queue-id",
      "--src-mac",
      "--dst-mac",
      "--src-ip",
      "--dst-ip",
      "--src-port",
      "--dst-port",
      "--block-bytes",
      "--blocks-per-burst",
      "--burst-size",
      "--cpu",
      "--duration-sec",
      "--stats-interval-ms",
      "--pattern",
  };

  for (const char* option : required_options) {
    SCOPED_TRACE(option);
    auto args = MakeValidArgsWithoutRateTarget();
    RemoveOptionAndValue(args, option);
    auto argv = ToArgv(args);

    EXPECT_THROW(static_cast<void>(demo::parse_args(static_cast<int>(argv.size()), argv.data())),
                 std::invalid_argument);
  }
}

TEST(CliTest, RejectsMutuallyExclusiveRateTargets) {
  auto args = MakeValidArgsWithoutRateTarget();
  args.insert(args.end(), {"--target-gbps", "10", "--target-pps", "1000000"});
  auto argv = ToArgv(args);

  EXPECT_THROW(static_cast<void>(demo::parse_args(static_cast<int>(argv.size()), argv.data())),
               std::invalid_argument);
}

TEST(CliTest, RejectsBlockBytesAboveUpperBound) {
  auto args = MakeValidArgsWithoutRateTarget();
  SetOptionValue(args, "--block-bytes", std::to_string(demo::kMaxBlockBytes + 4u));
  auto argv = ToArgv(args);

  EXPECT_THROW(static_cast<void>(demo::parse_args(static_cast<int>(argv.size()), argv.data())),
               std::invalid_argument);
}

TEST(CliTest, RejectsBlockBytesNotDivisibleByFour) {
  auto args = MakeValidArgsWithoutRateTarget();
  SetOptionValue(args, "--block-bytes", "4098");
  auto argv = ToArgv(args);

  EXPECT_THROW(static_cast<void>(demo::parse_args(static_cast<int>(argv.size()), argv.data())),
               std::invalid_argument);
}

TEST(CliTest, RejectsWraparoundSizedBlockBytesValue) {
  auto args = MakeValidArgsWithoutRateTarget();
  SetOptionValue(args, "--block-bytes", "4296217296");
  auto argv = ToArgv(args);

  EXPECT_THROW(static_cast<void>(demo::parse_args(static_cast<int>(argv.size()), argv.data())),
               std::invalid_argument);
}

TEST(CliTest, RejectsOversizedMacTokenWithInvalidArgument) {
  auto args = MakeValidArgsWithoutRateTarget();
  SetOptionValue(args, "--src-mac", "10000000000000000:00:00:00:00:01");
  auto argv = ToArgv(args);

  EXPECT_THROW(static_cast<void>(demo::parse_args(static_cast<int>(argv.size()), argv.data())),
               std::invalid_argument);
}

TEST(CliTest, RejectsOversizedIpv4TokenWithInvalidArgument) {
  auto args = MakeValidArgsWithoutRateTarget();
  SetOptionValue(args, "--src-ip", "4294967296.0.2.1");
  auto argv = ToArgv(args);

  EXPECT_THROW(static_cast<void>(demo::parse_args(static_cast<int>(argv.size()), argv.data())),
               std::invalid_argument);
}

TEST(CliTest, RejectsOversizedRateTokenWithInvalidArgument) {
  auto args = MakeValidArgsWithoutRateTarget();
  args.insert(args.end(), {"--target-gbps", "1e9999"});
  auto argv = ToArgv(args);

  EXPECT_THROW(static_cast<void>(demo::parse_args(static_cast<int>(argv.size()), argv.data())),
               std::invalid_argument);
}

TEST(CliTest, RejectsNonFiniteRateTokensWithInvalidArgument) {
  for (const char* token : {"nan", "inf", "-inf"}) {
    SCOPED_TRACE(token);
    auto args = MakeValidArgsWithoutRateTarget();
    args.insert(args.end(), {"--target-gbps", token});
    auto argv = ToArgv(args);

    EXPECT_THROW(static_cast<void>(demo::parse_args(static_cast<int>(argv.size()), argv.data())),
                 std::invalid_argument);
  }
}

TEST(CliTest, DefaultsToBestEffortModeWithoutRateTarget) {
  auto args = MakeValidArgsWithoutRateTarget();
  auto argv = ToArgv(args);

  const auto options = demo::parse_args(static_cast<int>(argv.size()), argv.data());

  EXPECT_EQ(options.ifname, "eth0");
  EXPECT_EQ(options.queue_id, 3u);
  EXPECT_EQ(options.src_port, 4000u);
  EXPECT_EQ(options.dst_port, 5000u);
  EXPECT_EQ(options.block_bytes, 4096u);
  EXPECT_EQ(options.pattern, "counter");
  EXPECT_EQ(options.src_mac[0], 0x02u);
  EXPECT_EQ(options.dst_mac[5], 0x02u);
  EXPECT_TRUE(demo::is_best_effort_mode(options));
  EXPECT_FALSE(options.target_gbps.has_value());
  EXPECT_FALSE(options.target_pps.has_value());
}

TEST(CliTest, DefaultsRequireZeroCopyOn) {
  auto args = MakeValidArgsWithoutRateTarget();
  auto argv = ToArgv(args);

  const auto options = demo::parse_args(static_cast<int>(argv.size()), argv.data());

  EXPECT_TRUE(options.require_zero_copy);
}

TEST(CliTest, PreservesAlternateSupportedPatternValues) {
  auto args = MakeValidArgsWithoutRateTarget();
  SetOptionValue(args, "--pattern", "random-lite");
  auto argv = ToArgv(args);

  const auto options = demo::parse_args(static_cast<int>(argv.size()), argv.data());

  EXPECT_EQ(options.pattern, "random-lite");
}

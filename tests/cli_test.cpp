#include <gtest/gtest.h>

#include "demo/cli.h"

TEST(CliTest, RejectsMissingInterfaceAndDestinationFields) {
  demo::RuntimeOptions options{};
  EXPECT_FALSE(demo::validate_runtime_options(options));
}

cmake_minimum_required(VERSION 3.25)

project(
  radar_sender
  VERSION 1.0.0
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
enable_testing()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(CompilerWarnings)
include(Dependencies)

add_executable(radar_sender_app
  src/app/main.cpp
)

target_compile_features(radar_sender_app PRIVATE cxx_std_20)
sender_apply_warnings(radar_sender_app)

add_executable(sender_unit_tests
  src/config/config_manager.cpp
  src/config/config_validation.cpp
  src/protocol/crc32c.cpp
  src/protocol/data_packet_builder.cpp
  src/protocol/heartbeat_builder.cpp
  src/protocol/protocol_encoder.cpp
  src/protocol/raw_data_generator.cpp
  tests/unit/config/config_manager_tests.cpp
  tests/integration/startup_config_tests.cpp
  tests/unit/protocol/data_packet_builder_tests.cpp
  tests/unit/protocol/heartbeat_builder_tests.cpp
  tests/unit/protocol/protocol_encoder_tests.cpp
  tests/unit/protocol/raw_data_generator_tests.cpp
  tests/unit/protocol/crc32c_tests.cpp
  tests/unit/support/byte_writer_tests.cpp
  tests/unit/support/status_tests.cpp
)

target_link_libraries(sender_unit_tests
  PRIVATE
    GTest::gtest_main
    tomlplusplus::tomlplusplus
)

target_compile_features(sender_unit_tests PRIVATE cxx_std_20)
sender_apply_warnings(sender_unit_tests)
target_include_directories(sender_unit_tests
  PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_compile_definitions(sender_unit_tests
  PRIVATE
    RADAR_SENDER_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)

include(GoogleTest)
gtest_discover_tests(sender_unit_tests DISCOVERY_MODE PRE_TEST)

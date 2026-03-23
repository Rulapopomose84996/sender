cmake_minimum_required(VERSION 3.20)

project(sender VERSION 0.1.0 LANGUAGES CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(CTest)
include(CompilerWarnings)

if(BUILD_TESTING)
  include(Dependencies)
endif()

add_library(sender_options INTERFACE)
target_compile_features(sender_options INTERFACE cxx_std_20)
target_include_directories(sender_options INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")

add_custom_target(sender_demo
  COMMENT "Placeholder demo target; real demo sources arrive in a later task"
)

find_program(CLANG_EXECUTABLE clang)
set(XDP_PROG_OBJECT "${CMAKE_CURRENT_BINARY_DIR}/xdp_prog.o")
if(CLANG_EXECUTABLE)
  add_custom_command(
    OUTPUT "${XDP_PROG_OBJECT}"
    COMMAND "${CLANG_EXECUTABLE}" -O2 -g -target bpf -D__TARGET_ARCH_x86
            -I/usr/include/x86_64-linux-gnu
            -c "${CMAKE_CURRENT_SOURCE_DIR}/src/xdp_prog.c"
            -o "${XDP_PROG_OBJECT}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/xdp_prog.c"
    VERBATIM
  )
  add_custom_target(xdp_prog_bpf ALL DEPENDS "${XDP_PROG_OBJECT}")
else()
  add_custom_target(xdp_prog_bpf ALL
    COMMAND "${CMAKE_COMMAND}" -E cmake_echo_color --cyan
            "clang not found; skipping xdp_prog.o build"
    VERBATIM
  )
endif()

if(BUILD_TESTING)
  include(GoogleTest)

  add_executable(demo_tests
    tests/protocol_test.cpp
    tests/packet_builder_test.cpp
    tests/iq_generator_test.cpp
    tests/cli_test.cpp
    tests/xdp_tx_test.cpp
    src/protocol.cpp
    src/iq_generator.cpp
    src/packet_builder.cpp
    src/stats.cpp
    src/cli.cpp
    src/xdp_tx.cpp
  )

  target_link_libraries(demo_tests PRIVATE sender_options GTest::gtest_main)
  sender_apply_warnings(demo_tests)
  target_compile_definitions(demo_tests PRIVATE
    SENDER_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
  )

  gtest_discover_tests(demo_tests DISCOVERY_TIMEOUT 30)
endif()

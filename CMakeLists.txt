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

add_executable(demo_sender
  src/main.cpp
  src/cli.cpp
  src/protocol.cpp
  src/iq_generator.cpp
  src/packet_builder.cpp
  src/stats.cpp
  src/xdp_tx.cpp
  src/tx_batch.cpp
)
target_link_libraries(demo_sender PRIVATE sender_options)
sender_apply_warnings(demo_sender)

add_custom_target(sender_demo
  DEPENDS demo_sender
  COMMENT "Convenience target for the sender demo"
)

option(SENDER_BUILD_XDP_PROG "Build the minimal XDP attach program" ON)
if(SENDER_BUILD_XDP_PROG)
  find_program(CLANG_EXECUTABLE clang)
  set(_xdp_include_paths /usr/include /usr/local/include)
  if(CMAKE_SYSROOT)
    list(PREPEND _xdp_include_paths
      "${CMAKE_SYSROOT}/usr/include"
      "${CMAKE_SYSROOT}/usr/local/include")
  endif()
  if(CMAKE_LIBRARY_ARCHITECTURE)
    list(PREPEND _xdp_include_paths
      "/usr/include/${CMAKE_LIBRARY_ARCHITECTURE}"
      "/usr/local/include/${CMAKE_LIBRARY_ARCHITECTURE}")
  endif()
  find_path(ASM_TYPES_INCLUDE_DIR
    NAMES asm/types.h
    PATHS ${_xdp_include_paths}
  )

  set(XDP_PROG_OBJECT "${CMAKE_CURRENT_BINARY_DIR}/xdp_prog.o")
  if(CLANG_EXECUTABLE AND ASM_TYPES_INCLUDE_DIR)
    add_custom_command(
      OUTPUT "${XDP_PROG_OBJECT}"
      COMMAND "${CLANG_EXECUTABLE}" -O2 -g -target bpf -D__TARGET_ARCH_x86
              -I${ASM_TYPES_INCLUDE_DIR}
              -c "${CMAKE_CURRENT_SOURCE_DIR}/src/xdp_prog.c"
              -o "${XDP_PROG_OBJECT}"
      DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/xdp_prog.c"
      VERBATIM
    )
    add_custom_target(xdp_prog_bpf ALL DEPENDS "${XDP_PROG_OBJECT}")
  else()
    add_custom_target(xdp_prog_bpf ALL
      COMMAND "${CMAKE_COMMAND}" -E cmake_echo_color --cyan
              "skipping xdp_prog.o build (clang or asm/types.h include path not found)"
      VERBATIM
    )
  endif()
else()
  add_custom_target(xdp_prog_bpf ALL
    COMMAND "${CMAKE_COMMAND}" -E cmake_echo_color --cyan
            "SENDER_BUILD_XDP_PROG=OFF; skipping xdp_prog.o build"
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
    tests/reassembly_fixture.cpp
    src/protocol.cpp
    src/iq_generator.cpp
    src/packet_builder.cpp
    src/stats.cpp
    src/cli.cpp
    src/xdp_tx.cpp
    src/tx_batch.cpp
  )

  target_link_libraries(demo_tests PRIVATE sender_options GTest::gtest_main)
  sender_apply_warnings(demo_tests)
  target_compile_definitions(demo_tests PRIVATE
    SENDER_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
    SENDER_BINARY_PATH="${CMAKE_CURRENT_BINARY_DIR}/demo_sender"
  )

  gtest_discover_tests(demo_tests DISCOVERY_TIMEOUT 30)
endif()

# Tests use boost-ext/ut (https://github.com/boost-ext/ut).
#
#   fluxion_add_test(<name> SOURCES <files...> [LIBRARIES <targets...>] [DEFINITIONS <defs...>])
#
# builds an executable <name> from test/ut_main.cpp and the given files, with
# the project's options and warnings, and registers it with CTest. Each
# executable is one CTest test; ut reports the individual test cases and
# assertions in its output. See test/TESTING.md for how to write tests.
function(fluxion_add_test name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES;DEFINITIONS")

  add_executable(${name} "${CMAKE_CURRENT_SOURCE_DIR}/ut_main.cpp" ${arg_SOURCES})
  target_link_libraries(${name} PRIVATE fluxion::fluxion_options Boost::ut ${arg_LIBRARIES})
  target_compile_definitions(${name} PRIVATE ${arg_DEFINITIONS})
  target_include_directories(${name} PRIVATE "${CMAKE_BINARY_DIR}/configured_files/include")
  fluxion_enable_warnings(${name})
  fluxion_configure_linker(${name})

  add_test(NAME ${name} COMMAND ${name})

  if(TARGET coverage)
    add_dependencies(coverage ${name})
    set_property(TARGET coverage APPEND PROPERTY fluxion_TEST_BINARIES "$<TARGET_FILE:${name}>")
  endif()
  if(TARGET mutation)
    add_dependencies(mutation ${name})
    set_property(TARGET mutation APPEND PROPERTY fluxion_TEST_BINARIES "$<TARGET_FILE:${name}>")
  endif()
endfunction()

# Tests that need to run: I/O, allocation, anything that cannot be constexpr
fluxion_add_test(
  tests
  SOURCES
  fluxion/execution_tests.cpp
  fluxion/fluxion_tests.cpp
  fluxion/host_device_tests.cpp
  fluxion/indexed_tests.cpp
  fluxion/number_tests.cpp
  examples/patterns_tests.cpp
  LIBRARIES
  fluxion::fluxion)

# Tests of constexpr code. STATIC_EXPECT checks at compile time, so if this
# target builds, its tests pass. They may go over Clang's default step limit:
# fluxion::fluxion raises it, and build_rules/ checks that it does.
fluxion_add_test(
  constexpr_tests
  SOURCES
  fluxion/derivative_constexpr_tests.cpp
  fluxion/execution_constexpr_tests.cpp
  fluxion/expr_constexpr_tests.cpp
  fluxion/function_components_constexpr_tests.cpp
  fluxion/function_constexpr_tests.cpp
  fluxion/function_data_constexpr_tests.cpp
  fluxion/indexed_constexpr_tests.cpp
  fluxion/number_constexpr_tests.cpp
  fluxion/options_constexpr_tests.cpp
  fluxion/print_constexpr_tests.cpp
  fluxion/simd_constexpr_tests.cpp
  fluxion/views_constexpr_tests.cpp
  build_rules/constexpr_steps_constexpr_tests.cpp
  LIBRARIES
  fluxion::fluxion)

# The same files with the compile-time check switched off, so that a failing
# constexpr test builds, reports the failing line and can be debugged.
fluxion_add_test(
  relaxed_constexpr_tests
  SOURCES
  fluxion/derivative_constexpr_tests.cpp
  fluxion/execution_constexpr_tests.cpp
  fluxion/expr_constexpr_tests.cpp
  fluxion/function_components_constexpr_tests.cpp
  fluxion/function_constexpr_tests.cpp
  fluxion/function_data_constexpr_tests.cpp
  fluxion/indexed_constexpr_tests.cpp
  fluxion/number_constexpr_tests.cpp
  fluxion/options_constexpr_tests.cpp
  fluxion/print_constexpr_tests.cpp
  fluxion/simd_constexpr_tests.cpp
  fluxion/views_constexpr_tests.cpp
  build_rules/constexpr_steps_constexpr_tests.cpp
  LIBRARIES
  fluxion::fluxion
  DEFINITIONS
  RELAXED_CONSTEXPR_TESTS)

# Complexity limits are part of the test suite, see cmake/Lizard.cmake
if(fluxion_LIZARD_COMMAND)
  add_test(
    NAME lizard
    COMMAND ${fluxion_LIZARD_COMMAND}
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()

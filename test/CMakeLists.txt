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
  sample_library/sample_library_tests.cpp
  examples/patterns_tests.cpp
  LIBRARIES
  fluxion::sample_library)

# Tests of constexpr code. STATIC_EXPECT checks at compile time, so if this
# target builds, its tests pass.
fluxion_add_test(
  constexpr_tests
  SOURCES
  sample_library/sample_library_constexpr_tests.cpp
  build_rules/constexpr_steps_constexpr_tests.cpp
  LIBRARIES
  fluxion::sample_library)

# The same files with the compile-time check switched off, so that a failing
# constexpr test builds, reports the failing line and can be debugged.
fluxion_add_test(
  relaxed_constexpr_tests
  SOURCES
  sample_library/sample_library_constexpr_tests.cpp
  build_rules/constexpr_steps_constexpr_tests.cpp
  LIBRARIES
  fluxion::sample_library
  DEFINITIONS
  RELAXED_CONSTEXPR_TESTS)

# Constexpr tests may go over Clang's default step limit, in both targets:
# `constexpr` variables are evaluated at compile time in the relaxed one too.
# clang-tidy reads these flags as well, but only the GCC build shows that its
# own setting (cmake/StaticAnalyzers.cmake) works.
foreach(target IN ITEMS constexpr_tests relaxed_constexpr_tests)
  if(CMAKE_CXX_COMPILER_ID MATCHES ".*Clang" AND MSVC)
    # clang-cl ignores the flag unless it is passed on with /clang:
    target_compile_options(${target} PRIVATE /clang:-fconstexpr-steps=${fluxion_CONSTEXPR_STEPS})
  elseif(CMAKE_CXX_COMPILER_ID MATCHES ".*Clang")
    target_compile_options(${target} PRIVATE -fconstexpr-steps=${fluxion_CONSTEXPR_STEPS})
  elseif(MSVC)
    target_compile_options(${target} PRIVATE /constexpr:steps${fluxion_CONSTEXPR_STEPS})
  endif()
endforeach()

# Complexity limits are part of the test suite, see cmake/Lizard.cmake
if(fluxion_LIZARD_COMMAND)
  add_test(
    NAME lizard
    COMMAND ${fluxion_LIZARD_COMMAND}
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()

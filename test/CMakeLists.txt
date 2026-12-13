# Tests use boost-ext/ut (https://github.com/boost-ext/ut).
#
#   myproject_add_test(<name> SOURCES <files...> [LIBRARIES <targets...>] [DEFINITIONS <defs...>])
#
# builds an executable <name> from test/ut_main.cpp and the given files, with
# the project's options and warnings, and registers it with CTest. Each
# executable is one CTest test; ut reports the individual test cases and
# assertions in its output. See test/TESTING.md for how to write tests.
function(myproject_add_test name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES;DEFINITIONS")

  add_executable(${name} "${CMAKE_CURRENT_SOURCE_DIR}/ut_main.cpp" ${arg_SOURCES})
  target_link_libraries(${name} PRIVATE myproject::myproject_options Boost::ut ${arg_LIBRARIES})
  target_compile_definitions(${name} PRIVATE ${arg_DEFINITIONS})
  target_include_directories(${name} PRIVATE "${CMAKE_BINARY_DIR}/configured_files/include")
  myproject_enable_warnings(${name})
  myproject_configure_linker(${name})

  add_test(NAME ${name} COMMAND ${name})

  if(TARGET coverage)
    add_dependencies(coverage ${name})
    set_property(TARGET coverage APPEND PROPERTY myproject_TEST_BINARIES "$<TARGET_FILE:${name}>")
  endif()
  if(TARGET mutation)
    add_dependencies(mutation ${name})
    set_property(TARGET mutation APPEND PROPERTY myproject_TEST_BINARIES "$<TARGET_FILE:${name}>")
  endif()
endfunction()

# Tests that need to run: I/O, allocation, anything that cannot be constexpr
myproject_add_test(
  tests
  SOURCES
  sample_library/sample_library_tests.cpp
  examples/patterns_tests.cpp
  LIBRARIES
  myproject::sample_library)

# Tests of constexpr code. STATIC_EXPECT checks at compile time, so if this
# target builds, its tests pass.
myproject_add_test(constexpr_tests SOURCES sample_library/sample_library_constexpr_tests.cpp LIBRARIES
                   myproject::sample_library)

# The same file with the compile-time check switched off, so that a failing
# constexpr test builds, reports the failing line and can be debugged.
myproject_add_test(
  relaxed_constexpr_tests
  SOURCES
  sample_library/sample_library_constexpr_tests.cpp
  LIBRARIES
  myproject::sample_library
  DEFINITIONS
  RELAXED_CONSTEXPR_TESTS)

# Complexity limits are part of the test suite, see cmake/Lizard.cmake
if(myproject_LIZARD_COMMAND)
  add_test(
    NAME lizard
    COMMAND ${myproject_LIZARD_COMMAND}
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
endif()

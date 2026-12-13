# Mutation testing with Mull (https://github.com/mull-project/mull), Clang only.
#
#   cmake --workflow --preset mutation
#
# builds the tests with Mull's compiler plugin, which plants mutants (small
# changes such as `+` to `-` or `<` to `<=`) in the library code. The
# `mutation` target then runs every test executable under mull-runner. A
# mutant that no test detects is reported as "Survived": the tests would not
# notice that bug. The run ends with the overall mutation score.
#
# Install the Mull package that matches the Clang major version from
# https://github.com/mull-project/mull/releases. mull.yml (repo root) picks
# the mutators and excludes tests and dependencies.
function(myproject_enable_mutation target)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES ".*Clang")
    message(${myproject_WARNING_TYPE} "Mutation testing with Mull needs Clang")
    return()
  endif()
  string(REGEX MATCH "^[0-9]+" _major "${CMAKE_CXX_COMPILER_VERSION}")
  find_file(
    MULL_PLUGIN
    NAMES mull-ir-frontend-${_major}
    PATHS /usr/lib /usr/local/lib /opt/homebrew/lib)
  find_program(MULL_RUNNER NAMES mull-runner-${_major})
  if(NOT MULL_PLUGIN OR NOT MULL_RUNNER)
    message(${myproject_WARNING_TYPE}
            "Mull for Clang ${_major} was requested but not found. Install the package from https://github.com/mull-project/mull/releases; do not disable the check.")
    return()
  endif()

  target_compile_options(${target} INTERFACE -fpass-plugin=${MULL_PLUGIN} -g -grecord-command-line -O0)

  # Test executables add themselves to this target in test/CMakeLists.txt.
  add_custom_target(
    mutation
    COMMAND
      ${CMAKE_COMMAND} "-DRUNNER=${MULL_RUNNER}"
      "-DBINARIES=$<JOIN:$<GENEX_EVAL:$<TARGET_PROPERTY:mutation,myproject_TEST_BINARIES>>,|>" -P
      "${PROJECT_SOURCE_DIR}/cmake/RunMutation.cmake"
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    USES_TERMINAL
    COMMENT "Running the tests against every mutant"
    VERBATIM)
endfunction()

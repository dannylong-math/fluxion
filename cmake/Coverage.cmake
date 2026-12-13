# Code coverage: line, branch and MC/DC with GCC and Clang, path coverage with GCC 15+.
#
#   cmake --workflow --preset coverage         # coverage-clang to force Clang
#
# configures a Debug build with coverage, builds it, runs every test and
# prints a per-file table. See cmake/RunCoverage.cmake for the report step.
#
#   GCC:   gcov instrumentation (--coverage), plus -fcondition-coverage (MC/DC,
#          GCC 14+) and -fpath-coverage (prime paths, GCC 15+). gcovr prints
#          the table; raw gcov JSON goes to coverage/raw/gcc/.
#   Clang: source-based coverage (-fprofile-instr-generate -fcoverage-mapping
#          -fcoverage-mcdc). llvm-cov prints the table; LCOV and JSON exports
#          go to coverage/raw/. Clang has no path coverage.

include(CheckCXXCompilerFlag)

# Instrument everything that links `target`.
function(myproject_enable_coverage target)
  string(REGEX MATCH "^[0-9]+" _compiler_major "${CMAKE_CXX_COMPILER_VERSION}")
  get_filename_component(_compiler_dir "${CMAKE_CXX_COMPILER}" REALPATH)
  get_filename_component(_compiler_dir "${_compiler_dir}" DIRECTORY)

  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    # Instrument only the library: functions defined in src/ and include/
    # (including header functions compiled inside test files), not tests.
    set(_flags --coverage -O0 -g "-fprofile-filter-files=^${PROJECT_SOURCE_DIR}/(src|include)/")
    set(_raw_flags -b)
    # These flags only work together with --coverage
    set(CMAKE_REQUIRED_FLAGS --coverage)
    set(CMAKE_REQUIRED_LINK_OPTIONS --coverage)
    check_cxx_compiler_flag(-fcondition-coverage myproject_HAS_CONDITION_COVERAGE)
    if(myproject_HAS_CONDITION_COVERAGE)
      list(APPEND _flags -fcondition-coverage)
      list(APPEND _raw_flags -g)
    endif()
    check_cxx_compiler_flag(-fpath-coverage myproject_HAS_PATH_COVERAGE)
    if(myproject_HAS_PATH_COVERAGE)
      list(APPEND _flags -fpath-coverage)
      list(APPEND _raw_flags -e)
    endif()
    target_compile_options(${target} INTERFACE ${_flags})
    target_link_options(${target} INTERFACE --coverage)

    find_program(GCOVR gcovr)
    if(NOT GCOVR)
      message(${myproject_WARNING_TYPE}
              "gcovr was requested (coverage) but not found. Install it with 'uv tool install \"gcovr>=8\"'.")
      return()
    endif()
    find_program(
      GCOV
      NAMES gcov-${_compiler_major} gcov
      HINTS "${_compiler_dir}")
    if(NOT GCOV)
      message(${myproject_WARNING_TYPE} "No gcov found for GCC ${CMAKE_CXX_COMPILER_VERSION}")
      return()
    endif()
    list(JOIN _raw_flags "|" _raw_flags) # a ';' list would be split into separate arguments
    set(_tool_args "-DGCOVR=${GCOVR}" "-DGCOV=${GCOV}" "-DRAW_FLAGS=${_raw_flags}")
  elseif(CMAKE_CXX_COMPILER_ID MATCHES ".*Clang")
    target_compile_options(${target} INTERFACE -fprofile-instr-generate -fcoverage-mapping -fcoverage-mcdc -O0 -g)
    target_link_options(${target} INTERFACE -fprofile-instr-generate)
    find_program(
      LLVM_PROFDATA
      NAMES llvm-profdata-${_compiler_major} llvm-profdata
      HINTS "${_compiler_dir}")
    find_program(
      LLVM_COV
      NAMES llvm-cov-${_compiler_major} llvm-cov
      HINTS "${_compiler_dir}")
    if(NOT LLVM_PROFDATA OR NOT LLVM_COV)
      message(${myproject_WARNING_TYPE}
              "llvm-profdata and llvm-cov ${_compiler_major} are needed for coverage with Clang (package llvm-${_compiler_major})")
      return()
    endif()
    set(_tool_args "-DLLVM_PROFDATA=${LLVM_PROFDATA}" "-DLLVM_COV=${LLVM_COV}")
  else()
    message(${myproject_WARNING_TYPE} "Coverage is only supported with GCC and Clang")
    return()
  endif()

  set(myproject_COVERAGE_MIN_LINES "0" CACHE STRING "Fail the coverage target below this line coverage (percent)")
  set(myproject_COVERAGE_MIN_BRANCHES "0" CACHE STRING
                                              "Fail the coverage target below this branch coverage (percent)")

  # Test executables add themselves to this target and to its
  # myproject_TEST_BINARIES property in test/CMakeLists.txt.
  add_custom_target(
    coverage
    COMMAND
      ${CMAKE_COMMAND} ${_tool_args} "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}" "-DBINARY_DIR=${PROJECT_BINARY_DIR}"
      "-DCTEST=${CMAKE_CTEST_COMMAND}" "-DCONFIG=$<CONFIG>" "-DMIN_LINES=${myproject_COVERAGE_MIN_LINES}"
      "-DMIN_BRANCHES=${myproject_COVERAGE_MIN_BRANCHES}"
      "-DBINARIES=$<JOIN:$<GENEX_EVAL:$<TARGET_PROPERTY:coverage,myproject_TEST_BINARIES>>,|>" -P
      "${PROJECT_SOURCE_DIR}/cmake/RunCoverage.cmake"
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
    USES_TERMINAL
    COMMENT "Running the tests and collecting coverage"
    VERBATIM)
endfunction()

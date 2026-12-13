# Script behind the `coverage` target (see cmake/Coverage.cmake): clears old
# counters, runs every test, then reports.
#
# Reports are written to <build dir>/coverage/:
#   coverage.txt   per-file table (GCC: with the line numbers no test executed)
#   summary.json   totals, easy to read from a script
#   index.html     annotated sources (GCC; html/index.html with Clang)
#   cobertura.xml  for CI services (GCC)
#   raw/           per-line data for tools: gcov JSON (gcc/), or clang.lcov and
#                  clang.json (llvm-cov export, with MC/DC records)

foreach(required SOURCE_DIR BINARY_DIR CTEST)
  if(NOT DEFINED ${required})
    message(FATAL_ERROR "RunCoverage.cmake needs -D${required}=...; run it through the `coverage` target")
  endif()
endforeach()

set(report_dir "${BINARY_DIR}/coverage")
file(REMOVE_RECURSE "${report_dir}" "${BINARY_DIR}/profraw")
file(MAKE_DIRECTORY "${report_dir}/raw")

# Counters accumulate across runs; start from zero so the report describes this run only
file(GLOB_RECURSE old_counters "${BINARY_DIR}/*.gcda")
if(old_counters)
  file(REMOVE ${old_counters})
endif()

execute_process(
  COMMAND "${CMAKE_COMMAND}" -E env "LLVM_PROFILE_FILE=${BINARY_DIR}/profraw/%p-%m.profraw" "${CTEST}" --test-dir
          "${BINARY_DIR}" -C "${CONFIG}" --output-on-failure
  RESULT_VARIABLE test_result)

if(DEFINED GCOVR)
  execute_process(
    COMMAND
      "${GCOVR}" --root "${SOURCE_DIR}" --filter "${SOURCE_DIR}/src/" --filter "${SOURCE_DIR}/include/"
      --gcov-executable "${GCOV}" --exclude-throw-branches --exclude-unreachable-branches
      --gcov-ignore-parse-errors=all --txt "${report_dir}/coverage.txt" --json-summary-pretty --json-summary
      "${report_dir}/summary.json" --html-details "${report_dir}/index.html" --cobertura-pretty --cobertura
      "${report_dir}/cobertura.xml" --print-summary --fail-under-line "${MIN_LINES}" --fail-under-branch
      "${MIN_BRANCHES}" "${BINARY_DIR}"
    RESULT_VARIABLE report_result)

  # Raw gcov JSON per object file. One directory each: two objects built from
  # the same source (constexpr_tests, relaxed_constexpr_tests) would
  # otherwise overwrite each other's output.
  string(REPLACE "|" ";" raw_flags "${RAW_FLAGS}")
  file(GLOB_RECURSE gcdas "${BINARY_DIR}/*.gcda")
  list(FILTER gcdas EXCLUDE REGEX "/_deps/")
  set(index 0)
  foreach(gcda IN LISTS gcdas)
    math(EXPR index "${index} + 1")
    set(out "${report_dir}/raw/gcc/${index}")
    file(MAKE_DIRECTORY "${out}")
    execute_process(
      COMMAND "${GCOV}" -j ${raw_flags} "${gcda}"
      WORKING_DIRECTORY "${out}"
      OUTPUT_QUIET ERROR_QUIET)
  endforeach()
else()
  string(REPLACE "|" ";" binaries "${BINARIES}")
  list(POP_FRONT binaries first)
  set(objects "${first}")
  foreach(binary IN LISTS binaries)
    list(APPEND objects -object "${binary}")
  endforeach()
  set(profdata "${report_dir}/coverage.profdata")
  file(GLOB profraws "${BINARY_DIR}/profraw/*.profraw")
  execute_process(COMMAND "${LLVM_PROFDATA}" merge -sparse ${profraws} -o "${profdata}" RESULT_VARIABLE report_result)
  if(report_result EQUAL 0)
    set(common -instr-profile=${profdata} ${objects} "${SOURCE_DIR}/src" "${SOURCE_DIR}/include")
    execute_process(COMMAND "${LLVM_COV}" report -show-branch-summary -show-mcdc-summary ${common}
                    OUTPUT_FILE "${report_dir}/coverage.txt")
    execute_process(COMMAND "${LLVM_COV}" export -format=lcov ${common} OUTPUT_FILE "${report_dir}/raw/clang.lcov")
    execute_process(COMMAND "${LLVM_COV}" export ${common} OUTPUT_FILE "${report_dir}/raw/clang.json")
    execute_process(COMMAND "${LLVM_COV}" export -summary-only ${common} OUTPUT_FILE "${report_dir}/summary.json")
    execute_process(COMMAND "${LLVM_COV}" show -format=html -show-branches=count -show-mcdc
                            "-output-dir=${report_dir}/html" ${common})

    file(READ "${report_dir}/summary.json" summary)
    string(JSON lines GET "${summary}" data 0 totals lines percent)
    string(JSON branches GET "${summary}" data 0 totals branches percent)
    if(lines LESS MIN_LINES OR branches LESS MIN_BRANCHES)
      set(report_result 1)
    endif()
  endif()
endif()

if(EXISTS "${report_dir}/coverage.txt")
  file(READ "${report_dir}/coverage.txt" table)
  message("${table}")
  if(DEFINED GCOVR)
    message("The 'Missing' column lists the line numbers that no test executed.")
  else()
    message("Uncovered lines and branches: ${report_dir}/html/index.html")
  endif()
  message("Reports: ${report_dir}")
endif()

if(NOT test_result EQUAL 0)
  message(FATAL_ERROR "Tests failed; the coverage numbers above are incomplete")
endif()
if(NOT report_result EQUAL 0)
  message(
    FATAL_ERROR
      "The coverage report failed or coverage is below the required minimum (lines ${MIN_LINES}%, branches ${MIN_BRANCHES}%)")
endif()

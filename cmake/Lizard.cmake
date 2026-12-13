# Lizard - a cyclomatic complexity analyzer (https://github.com/terryyin/lizard)
#
# Adds the targets `lizard` (fails on any function over a limit) and
# `lizard_html` (report in the build directory), and registers the check
# with CTest as `lizard` so that a plain `ctest` run enforces the limits.
function(fluxion_enable_lizard)
  find_program(LIZARD lizard)
  if(NOT LIZARD)
    message(${fluxion_WARNING_TYPE}
            "lizard was requested but not found. Install it with 'uv tool install lizard'; do not disable the check.")
    return()
  endif()

  set(fluxion_LIZARD_CCN "15" CACHE STRING "Maximum cyclomatic complexity of a function")
  set(fluxion_LIZARD_LENGTH "100" CACHE STRING "Maximum length of a function in lines")
  set(fluxion_LIZARD_ARGUMENTS "6" CACHE STRING "Maximum number of parameters of a function")

  set(LIZARD_ARGS
      --CCN
      ${fluxion_LIZARD_CCN}
      --length
      ${fluxion_LIZARD_LENGTH}
      --arguments
      ${fluxion_LIZARD_ARGUMENTS}
      --languages
      cpp
      "${PROJECT_SOURCE_DIR}/include"
      "${PROJECT_SOURCE_DIR}/src")

  add_custom_target(
    lizard
    COMMAND ${LIZARD} ${LIZARD_ARGS} --warnings_only
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    COMMENT "Checking function complexity with lizard"
    VERBATIM)

  add_custom_target(
    lizard_html
    COMMAND ${LIZARD} ${LIZARD_ARGS} --html --output_file "${PROJECT_BINARY_DIR}/lizard_report.html"
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    COMMENT "Writing ${PROJECT_BINARY_DIR}/lizard_report.html"
    VERBATIM)

  set(fluxion_LIZARD_COMMAND
      ${LIZARD} ${LIZARD_ARGS} --warnings_only
      CACHE INTERNAL "Command line that checks function complexity")

  message(
    STATUS
      "lizard enabled: complexity <= ${fluxion_LIZARD_CCN}, length <= ${fluxion_LIZARD_LENGTH} lines, parameters <= ${fluxion_LIZARD_ARGUMENTS}"
  )
endfunction()

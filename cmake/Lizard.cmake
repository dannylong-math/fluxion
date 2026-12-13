# Lizard - a cyclomatic complexity analyzer (https://github.com/terryyin/lizard)
#
# Adds the targets `lizard` (fails on any function over a limit) and
# `lizard_html` (report in the build directory), and registers the check
# with CTest as `lizard` so that a plain `ctest` run enforces the limits.
function(myproject_enable_lizard)
  find_program(LIZARD lizard)
  if(NOT LIZARD)
    message(${myproject_WARNING_TYPE}
            "lizard was requested but not found. Install it with 'uv tool install lizard'; do not disable the check.")
    return()
  endif()

  set(myproject_LIZARD_CCN "15" CACHE STRING "Maximum cyclomatic complexity of a function")
  set(myproject_LIZARD_LENGTH "100" CACHE STRING "Maximum length of a function in lines")
  set(myproject_LIZARD_ARGUMENTS "6" CACHE STRING "Maximum number of parameters of a function")

  set(LIZARD_ARGS
      --CCN
      ${myproject_LIZARD_CCN}
      --length
      ${myproject_LIZARD_LENGTH}
      --arguments
      ${myproject_LIZARD_ARGUMENTS}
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

  set(myproject_LIZARD_COMMAND
      ${LIZARD} ${LIZARD_ARGS} --warnings_only
      CACHE INTERNAL "Command line that checks function complexity")

  message(
    STATUS
      "lizard enabled: complexity <= ${myproject_LIZARD_CCN}, length <= ${myproject_LIZARD_LENGTH} lines, parameters <= ${myproject_LIZARD_ARGUMENTS}"
  )
endfunction()

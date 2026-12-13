# Script behind the `mutation` target (see cmake/Mull.cmake). Runs each test
# executable under mull-runner and prints the overall score last:
#   Mutation score: <killed * 100 / total>%

string(REPLACE "|" ";" binaries "${BINARIES}")
set(killed 0)
set(total 0)
foreach(binary IN LISTS binaries)
  execute_process(COMMAND "${RUNNER}" -ide-reporter-show-killed "${binary}" OUTPUT_VARIABLE out ERROR_VARIABLE out)
  message("${out}")
  # mull-runner reports "Survived mutants (S/T):" (or none survived)
  if(out MATCHES "Survived mutants \\(([0-9]+)/([0-9]+)\\)")
    math(EXPR killed "${killed} + ${CMAKE_MATCH_2} - ${CMAKE_MATCH_1}")
    math(EXPR total "${total} + ${CMAKE_MATCH_2}")
  elseif(out MATCHES "Killed mutants \\(([0-9]+)/([0-9]+)\\)")
    math(EXPR killed "${killed} + ${CMAKE_MATCH_1}")
    math(EXPR total "${total} + ${CMAKE_MATCH_2}")
  endif()
endforeach()

if(total EQUAL 0)
  message(FATAL_ERROR "Mull found no mutants: is the library built with the Mull plugin (mutation preset)?")
endif()
math(EXPR score "${killed} * 100 / ${total}")
message("Mutants: ${total}, killed: ${killed}")
message("Mutation score: ${score}%")

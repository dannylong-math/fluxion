# Small programs that use the library as an application would. They show what
# the public API is like to use, and keep it compiling.
#
#   fluxion_add_example(<name> SOURCES <files...> [LIBRARIES <targets...>] [STUBBED])
#
# builds <name> with the project's options and warnings and runs it as a
# CTest test that passes when it exits with 0. The option `STUBBED` builds it
# without running it, for an example of an API whose functions are still
# placeholders (the `design-api` workflow). Whoever implements the last of
# them removes the option.
function(fluxion_add_example name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "STUBBED" "" "SOURCES;LIBRARIES")

  add_executable(${name} ${arg_SOURCES})
  target_link_libraries(${name} PRIVATE fluxion::fluxion_options ${arg_LIBRARIES})
  fluxion_enable_warnings(${name})
  fluxion_configure_linker(${name})

  # An example is not a test: it must not count as coverage
  if(NOT arg_STUBBED AND NOT TARGET coverage)
    add_test(NAME ${name} COMMAND ${name})
  endif()
endfunction()

fluxion_add_example(number_example SOURCES number_example.cpp LIBRARIES fluxion::fluxion)

fluxion_add_example(
  scalar_function_example
  SOURCES
  scalar_function_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  derivative_example
  SOURCES
  derivative_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  math_functions_example
  SOURCES
  math_functions_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  print_example
  SOURCES
  print_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  number_type_example
  SOURCES
  number_type_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  options_example
  SOURCES
  options_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  simd_example
  SOURCES
  simd_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  mixing_rule_example
  SOURCES
  mixing_rule_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  gradient_example
  SOURCES
  gradient_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  hessian_example
  SOURCES
  hessian_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  reactions_example
  SOURCES
  reactions_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  ideal_gas_example
  SOURCES
  ideal_gas_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  mesh_example
  SOURCES
  mesh_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  matrix_example
  SOURCES
  matrix_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  bind_example
  SOURCES
  bind_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)
fluxion_add_example(
  parallel_example
  SOURCES
  parallel_example.cpp
  LIBRARIES
  fluxion::fluxion
  STUBBED)

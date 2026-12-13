include(cmake/LibFuzzer.cmake)
include(CMakeDependentOption)
include(CheckCXXCompilerFlag)


include(CheckCXXSourceCompiles)


macro(fluxion_supports_sanitizers)
  if((CMAKE_CXX_COMPILER_ID MATCHES ".*Clang.*" OR CMAKE_CXX_COMPILER_ID MATCHES ".*GNU.*") AND NOT WIN32)

    message(STATUS "Sanity checking UndefinedBehaviorSanitizer, it should be supported on this platform")
    set(TEST_PROGRAM "int main() { return 0; }")

    # Check if UndefinedBehaviorSanitizer works at link time
    set(CMAKE_REQUIRED_FLAGS "-fsanitize=undefined")
    set(CMAKE_REQUIRED_LINK_OPTIONS "-fsanitize=undefined")
    check_cxx_source_compiles("${TEST_PROGRAM}" HAS_UBSAN_LINK_SUPPORT)

    if(HAS_UBSAN_LINK_SUPPORT)
      message(STATUS "UndefinedBehaviorSanitizer is supported at both compile and link time.")
      set(SUPPORTS_UBSAN ON)
    else()
      message(WARNING "UndefinedBehaviorSanitizer is NOT supported at link time.")
      set(SUPPORTS_UBSAN OFF)
    endif()
  else()
    set(SUPPORTS_UBSAN OFF)
  endif()

  if((CMAKE_CXX_COMPILER_ID MATCHES ".*Clang.*" OR CMAKE_CXX_COMPILER_ID MATCHES ".*GNU.*") AND WIN32)
    set(SUPPORTS_ASAN OFF)
  else()
    if (NOT WIN32)
      message(STATUS "Sanity checking AddressSanitizer, it should be supported on this platform")
      set(TEST_PROGRAM "int main() { return 0; }")

      # Check if AddressSanitizer works at link time
      set(CMAKE_REQUIRED_FLAGS "-fsanitize=address")
      set(CMAKE_REQUIRED_LINK_OPTIONS "-fsanitize=address")
      check_cxx_source_compiles("${TEST_PROGRAM}" HAS_ASAN_LINK_SUPPORT)

      if(HAS_ASAN_LINK_SUPPORT)
        message(STATUS "AddressSanitizer is supported at both compile and link time.")
        set(SUPPORTS_ASAN ON)
      else()
        message(WARNING "AddressSanitizer is NOT supported at link time.")
        set(SUPPORTS_ASAN OFF)
      endif()
    else()
      set(SUPPORTS_ASAN ON)
    endif()
  endif()
endmacro()

macro(fluxion_setup_options)
  option(fluxion_ENABLE_HARDENING "Enable hardening" ON)
  option(fluxion_ENABLE_COVERAGE "Enable coverage reporting" OFF)
  option(fluxion_BUILD_BENCHMARKS "Build the nanobench microbenchmarks in benchmark/" OFF)
  option(fluxion_ENABLE_MUTATION "Instrument for mutation testing with Mull (Clang only)" OFF)
  option(fluxion_ENABLE_DOXYGEN "Add the doxygen-docs target" OFF)
  cmake_dependent_option(
    fluxion_ENABLE_GLOBAL_HARDENING
    "Attempt to push hardening options to built dependencies"
    ON
    fluxion_ENABLE_HARDENING
    OFF)

  fluxion_supports_sanitizers()

  if(NOT PROJECT_IS_TOP_LEVEL OR fluxion_PACKAGING_MAINTAINER_MODE)
    option(fluxion_ENABLE_IPO "Enable IPO/LTO" OFF)
    option(fluxion_WARNINGS_AS_ERRORS "Treat Warnings As Errors" OFF)
    option(fluxion_ENABLE_SANITIZER_ADDRESS "Enable address sanitizer" OFF)
    option(fluxion_ENABLE_SANITIZER_LEAK "Enable leak sanitizer" OFF)
    option(fluxion_ENABLE_SANITIZER_UNDEFINED "Enable undefined sanitizer" OFF)
    option(fluxion_ENABLE_SANITIZER_THREAD "Enable thread sanitizer" OFF)
    option(fluxion_ENABLE_SANITIZER_MEMORY "Enable memory sanitizer" OFF)
    option(fluxion_ENABLE_UNITY_BUILD "Enable unity builds" OFF)
    option(fluxion_ENABLE_CLANG_TIDY "Enable clang-tidy" OFF)
    option(fluxion_ENABLE_INCLUDE_WHAT_YOU_USE "Enable include-what-you-use" OFF)
    option(fluxion_ENABLE_CPPCHECK "Enable cpp-check analysis" OFF)
    option(fluxion_ENABLE_LIZARD "Enable Lizard complexity analysis" OFF)
    option(fluxion_ENABLE_PCH "Enable precompiled headers" OFF)
    option(fluxion_ENABLE_CACHE "Enable ccache" OFF)
  else()
    option(fluxion_ENABLE_IPO "Enable IPO/LTO" ON)
    option(fluxion_WARNINGS_AS_ERRORS "Treat Warnings As Errors" ON)
    option(fluxion_ENABLE_SANITIZER_ADDRESS "Enable address sanitizer" ${SUPPORTS_ASAN})
    option(fluxion_ENABLE_SANITIZER_LEAK "Enable leak sanitizer" OFF)
    option(fluxion_ENABLE_SANITIZER_UNDEFINED "Enable undefined sanitizer" ${SUPPORTS_UBSAN})
    option(fluxion_ENABLE_SANITIZER_THREAD "Enable thread sanitizer" OFF)
    option(fluxion_ENABLE_SANITIZER_MEMORY "Enable memory sanitizer" OFF)
    option(fluxion_ENABLE_UNITY_BUILD "Enable unity builds" OFF)
    option(fluxion_ENABLE_CLANG_TIDY "Enable clang-tidy" ON)
    option(fluxion_ENABLE_INCLUDE_WHAT_YOU_USE "Enable include-what-you-use" OFF)
    option(fluxion_ENABLE_CPPCHECK "Enable cpp-check analysis" ON)
    option(fluxion_ENABLE_LIZARD "Enable Lizard complexity analysis" ON)
    option(fluxion_ENABLE_PCH "Enable precompiled headers" OFF)
    option(fluxion_ENABLE_CACHE "Enable ccache" ON)
  endif()

  if(NOT PROJECT_IS_TOP_LEVEL)
    mark_as_advanced(
      fluxion_ENABLE_IPO
      fluxion_WARNINGS_AS_ERRORS
      fluxion_ENABLE_SANITIZER_ADDRESS
      fluxion_ENABLE_SANITIZER_LEAK
      fluxion_ENABLE_SANITIZER_UNDEFINED
      fluxion_ENABLE_SANITIZER_THREAD
      fluxion_ENABLE_SANITIZER_MEMORY
      fluxion_ENABLE_UNITY_BUILD
      fluxion_ENABLE_CLANG_TIDY
      fluxion_ENABLE_INCLUDE_WHAT_YOU_USE
      fluxion_ENABLE_CPPCHECK
      fluxion_ENABLE_LIZARD
      fluxion_ENABLE_COVERAGE
      fluxion_ENABLE_PCH
      fluxion_ENABLE_CACHE)
  endif()

  fluxion_check_libfuzzer_support(LIBFUZZER_SUPPORTED)
  if(LIBFUZZER_SUPPORTED AND (fluxion_ENABLE_SANITIZER_ADDRESS OR fluxion_ENABLE_SANITIZER_THREAD OR fluxion_ENABLE_SANITIZER_UNDEFINED))
    set(DEFAULT_FUZZER ON)
  else()
    set(DEFAULT_FUZZER OFF)
  endif()

  option(fluxion_BUILD_FUZZ_TESTS "Enable fuzz testing executable" ${DEFAULT_FUZZER})

endmacro()

macro(fluxion_global_options)
  if(fluxion_ENABLE_IPO)
    include(cmake/InterproceduralOptimization.cmake)
    fluxion_enable_ipo()
  endif()

  fluxion_supports_sanitizers()

  if(fluxion_ENABLE_HARDENING AND fluxion_ENABLE_GLOBAL_HARDENING)
    include(cmake/Hardening.cmake)
    if(NOT SUPPORTS_UBSAN 
       OR fluxion_ENABLE_SANITIZER_UNDEFINED
       OR fluxion_ENABLE_SANITIZER_ADDRESS
       OR fluxion_ENABLE_SANITIZER_THREAD
       OR fluxion_ENABLE_SANITIZER_LEAK)
      set(ENABLE_UBSAN_MINIMAL_RUNTIME FALSE)
    else()
      set(ENABLE_UBSAN_MINIMAL_RUNTIME TRUE)
    endif()
    fluxion_enable_hardening(fluxion_options ON ${ENABLE_UBSAN_MINIMAL_RUNTIME})
  endif()
endmacro()

macro(fluxion_local_options)
  if(PROJECT_IS_TOP_LEVEL)
    include(cmake/StandardProjectSettings.cmake)
  endif()

  add_library(fluxion_warnings INTERFACE)
  add_library(fluxion_options INTERFACE)

  include(cmake/CompilerWarnings.cmake)
  fluxion_set_project_warnings(
    fluxion_warnings
    ""
    ""
    ""
    "")

  include(cmake/Linker.cmake)
  # Must configure each target with linker options, we're avoiding setting it globally for now

  include(cmake/Sanitizers.cmake)
  fluxion_enable_sanitizers(
    fluxion_options
    ${fluxion_ENABLE_SANITIZER_ADDRESS}
    ${fluxion_ENABLE_SANITIZER_LEAK}
    ${fluxion_ENABLE_SANITIZER_UNDEFINED}
    ${fluxion_ENABLE_SANITIZER_THREAD}
    ${fluxion_ENABLE_SANITIZER_MEMORY})

  set_target_properties(fluxion_options PROPERTIES UNITY_BUILD ${fluxion_ENABLE_UNITY_BUILD})

  if(fluxion_ENABLE_PCH)
    target_precompile_headers(
      fluxion_options
      INTERFACE
      <vector>
      <string>
      <utility>)
  endif()

  if(fluxion_ENABLE_CACHE)
    include(cmake/Cache.cmake)
    fluxion_enable_cache()
  endif()

  include(cmake/StaticAnalyzers.cmake)
  if(fluxion_ENABLE_CLANG_TIDY)
    fluxion_enable_clang_tidy(fluxion_options ${fluxion_WARNINGS_AS_ERRORS})
  endif()

  if(fluxion_ENABLE_INCLUDE_WHAT_YOU_USE)
    fluxion_enable_include_what_you_use()
  endif()

  if(fluxion_ENABLE_CPPCHECK)
    fluxion_enable_cppcheck(${fluxion_WARNINGS_AS_ERRORS} "" # override cppcheck options
    )
  endif()

  if(fluxion_ENABLE_LIZARD)
    include(cmake/Lizard.cmake)
    fluxion_enable_lizard()
  endif()

  if(fluxion_ENABLE_COVERAGE)
    include(cmake/Coverage.cmake)
    fluxion_enable_coverage(fluxion_options)
  endif()

  if(fluxion_ENABLE_MUTATION)
    include(cmake/Mull.cmake)
    fluxion_enable_mutation(fluxion_options)
  endif()

  if(fluxion_WARNINGS_AS_ERRORS)
    check_cxx_compiler_flag("-Wl,--fatal-warnings" LINKER_FATAL_WARNINGS)
    if(LINKER_FATAL_WARNINGS)
      # This is not working consistently, so disabling for now
      # target_link_options(fluxion_options INTERFACE -Wl,--fatal-warnings)
    endif()
  endif()

  if(fluxion_ENABLE_HARDENING AND NOT fluxion_ENABLE_GLOBAL_HARDENING)
    include(cmake/Hardening.cmake)
    if(NOT SUPPORTS_UBSAN 
       OR fluxion_ENABLE_SANITIZER_UNDEFINED
       OR fluxion_ENABLE_SANITIZER_ADDRESS
       OR fluxion_ENABLE_SANITIZER_THREAD
       OR fluxion_ENABLE_SANITIZER_LEAK)
      set(ENABLE_UBSAN_MINIMAL_RUNTIME FALSE)
    else()
      set(ENABLE_UBSAN_MINIMAL_RUNTIME TRUE)
    endif()
    fluxion_enable_hardening(fluxion_options OFF ${ENABLE_UBSAN_MINIMAL_RUNTIME})
  endif()

endmacro()

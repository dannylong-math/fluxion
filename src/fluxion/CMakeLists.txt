# The library is header only: the headers are in include/fluxion/, and linking
# fluxion::fluxion gives a target their path and the flags they need.
add_library(fluxion INTERFACE)
add_library(fluxion::fluxion ALIAS fluxion)

target_include_directories(fluxion INTERFACE $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>)
target_compile_features(fluxion INTERFACE cxx_std_${CMAKE_CXX_STANDARD})

# Symbolic work at compile time takes more steps than Clang and MSVC allow by
# default. The flags are chosen where the library is used, so that an installed
# copy works with any compiler. -Xclang because clang-cl ignores the plain flag.
# GCC gets no flag, see cmake/StaticAnalyzers.cmake.
target_compile_options(
  fluxion
  INTERFACE
    "$<$<COMPILE_LANG_AND_ID:CXX,Clang,AppleClang>:SHELL:-Xclang -fconstexpr-steps=${fluxion_CONSTEXPR_STEPS}>"
    "$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/constexpr:steps${fluxion_CONSTEXPR_STEPS}>")

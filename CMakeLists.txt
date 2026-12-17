cmake_minimum_required(VERSION 3.29)

# Do not scan sources for C++20 module imports: clang-tidy cannot follow
# them yet. Remove this line once the project uses modules.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# This template attempts to be "fetch_content"-able
# so that it works well with tools like CPM or other
# manual dependency management

# Only set the cxx_standard if it is not set by someone else
if(NOT DEFINED CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 23)
endif()

# strongly encouraged to enable this globally to avoid conflicts between
# -Wpedantic being enabled and -std=c++20 and -std=gnu++20 for example
# when compiling with PCH enabled
set(CMAKE_CXX_EXTENSIONS OFF)

# Set this to ON for a project that only builds with Clang, for example one
# that uses the Enzyme plugin. Configuring with any other compiler then stops
# with an error, and CI (which reads this exact line) drops its GCC jobs.
set(fluxion_CLANG_ONLY OFF)

# Set the project name and language
project(
  fluxion
  VERSION 0.0.1
  DESCRIPTION ""
  HOMEPAGE_URL "https://github.com/dannylong-math/fluxion"
  LANGUAGES CXX C)

if(fluxion_CLANG_ONLY AND NOT CMAKE_CXX_COMPILER_ID MATCHES ".*Clang")
  message(
    FATAL_ERROR
      "fluxion only builds with Clang, but the C++ compiler is ${CMAKE_CXX_COMPILER_ID} (${CMAKE_CXX_COMPILER}). "
      "Configure with a *-clang-* preset, or pass -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ in a fresh build directory."
  )
endif()

include(cmake/PreventInSourceBuilds.cmake)
include(ProjectOptions.cmake)

fluxion_setup_options()

# A requested tool that is missing is an error when warnings are errors,
# so that a check is never skipped silently.
if(fluxion_WARNINGS_AS_ERRORS)
  set(fluxion_WARNING_TYPE SEND_ERROR)
else()
  set(fluxion_WARNING_TYPE WARNING)
endif()

fluxion_global_options()
include(Dependencies.cmake)
fluxion_setup_dependencies()

fluxion_local_options()

# don't know if this should be set globally from here or not...
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

set(GIT_SHA
    "Unknown"
    CACHE STRING "SHA this build was generated from")
string(
  SUBSTRING "${GIT_SHA}"
            0
            8
            GIT_SHORT_SHA)

target_compile_features(fluxion_options INTERFACE cxx_std_${CMAKE_CXX_STANDARD})

add_library(fluxion::fluxion_options ALIAS fluxion_options)
add_library(fluxion::fluxion_warnings ALIAS fluxion_warnings)

# configure files based on CMake configuration options
add_subdirectory(configured_files)

# Adding the src:
add_subdirectory(src)

# Don't even look at tests if we're not top level
if(NOT PROJECT_IS_TOP_LEVEL)
  return()
endif()

# Adding the tests:
include(CTest)

if(BUILD_TESTING)
  add_subdirectory(test)
  add_subdirectory(examples)
endif()

if(fluxion_BUILD_BENCHMARKS)
  add_subdirectory(benchmark)
endif()

if(fluxion_ENABLE_DOXYGEN)
  include(cmake/Doxygen.cmake)
  fluxion_enable_doxygen("")
endif()

if(fluxion_BUILD_FUZZ_TESTS)
  message(STATUS "Building fuzz tests with libFuzzer https://www.llvm.org/docs/LibFuzzer.html")
  if(NOT fluxion_ENABLE_SANITIZER_ADDRESS AND NOT fluxion_ENABLE_SANITIZER_THREAD)
    message(WARNING "You need asan or tsan enabled for meaningful fuzz testing")
  endif()
  add_subdirectory(fuzz_test)
endif()

# If MSVC is being used, and ASAN is enabled, we need to set the debugger environment
# so that it behaves well with MSVC's debugger, and we can run the target from visual studio
if(MSVC)
  get_all_installable_targets(all_targets)
  message("all_targets=${all_targets}")
  set_target_properties(${all_targets} PROPERTIES VS_DEBUGGER_ENVIRONMENT "PATH=$(VC_ExecutablePath_x64);%PATH%")
endif()

if(CMAKE_SKIP_INSTALL_RULES)
  return()
endif()

include(cmake/PackageProject.cmake)

# fluxion_package_project also installs generated headers from this directory.
# There are none, but installing fails if the directory does not exist.
file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/include")

# Add other targets that you want installed here
fluxion_package_project(
  TARGETS
  fluxion
  fluxion_options
  fluxion_warnings)

# Experience shows that explicit package naming can help make it easier to sort
# out potential ABI related issues before they start, while helping you
# track a build to a specific GIT SHA
set(CPACK_PACKAGE_FILE_NAME
    "${CMAKE_PROJECT_NAME}-${CMAKE_PROJECT_VERSION}-${GIT_SHORT_SHA}-${CMAKE_SYSTEM_NAME}-${CMAKE_BUILD_TYPE}-${CMAKE_CXX_COMPILER_ID}-${CMAKE_CXX_COMPILER_VERSION}"
)

include(CPack)

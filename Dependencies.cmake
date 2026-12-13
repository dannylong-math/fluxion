include(cmake/CPM.cmake)

# Done as a function so that updates to variables like
# CMAKE_CXX_FLAGS don't propagate out to other
# targets
function(myproject_setup_dependencies)

  # For each dependency, see if it's
  # already been provided to us by a parent project.
  #
  # Always pin a release (VERSION or a GIT_TAG that is a tag or commit),
  # never a branch, and mark dependencies SYSTEM so that their headers do
  # not trip this project's warnings and static analysis.

  # Unit testing framework. Only needed when this is the top level project.
  # Pinned to a commit after 2.3.1: earlier versions drop tags on
  # parameterized tests (`tag("x") / "name"_test = [](auto) {} | values`).
  # Move back to a release tag once 2.3.2 or newer is out.
  if(PROJECT_IS_TOP_LEVEL AND NOT TARGET Boost::ut)
    cpmaddpackage(
      NAME
      ut
      GIT_TAG
      09e8a3e570fd404e9869423333e31aae0150a5e6
      GITHUB_REPOSITORY
      "boost-ext/ut"
      SYSTEM
      YES
      EXCLUDE_FROM_ALL
      YES
      OPTIONS
      "BOOST_UT_DISABLE_MODULE ON")
  endif()

  # Microbenchmarks (benchmark/), only in the `bench` preset.
  if(PROJECT_IS_TOP_LEVEL
     AND myproject_BUILD_BENCHMARKS
     AND NOT TARGET nanobench)
    cpmaddpackage(
      NAME
      nanobench
      VERSION
      4.3.11
      GITHUB_REPOSITORY
      "martinus/nanobench"
      DOWNLOAD_ONLY
      YES)
    # Header only: benchmark/benchmarks.cpp defines ANKERL_NANOBENCH_IMPLEMENT.
    add_library(nanobench INTERFACE)
    target_include_directories(nanobench SYSTEM INTERFACE "${nanobench_SOURCE_DIR}/src/include")
  endif()

endfunction()

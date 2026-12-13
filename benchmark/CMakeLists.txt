# Microbenchmarks with nanobench (https://github.com/martinus/nanobench).
#
#   cmake --preset bench && cmake --build out/build/bench
#   out/build/bench/benchmark/benchmarks > results.json
#
# The executable prints the results as JSON on stdout and a readable table on
# stderr. Name each benchmark after the qualified function it measures,
# optionally followed by '/' and the input: `myproject::dot/1024`. Tools
# (agentboard) match results to functions by that name.
add_executable(benchmarks benchmarks.cpp sample_library_bench.cpp)
target_link_libraries(benchmarks PRIVATE myproject::myproject_options myproject::sample_library nanobench)
myproject_enable_warnings(benchmarks)
myproject_configure_linker(benchmarks)

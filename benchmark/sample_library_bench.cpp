#include <nanobench.h>

#include <myproject/sample_library.hpp>

#include "benchmarks.hpp"

void bench_sample_library(ankerl::nanobench::Bench &bench)
{
  // Inputs go through doNotOptimizeAway so the compiler cannot fold the call
  // into a constant; results too, so it cannot drop the call.
  int input = 10;
  bench.run("factorial/10", [&] {
    ankerl::nanobench::doNotOptimizeAway(input);
    ankerl::nanobench::doNotOptimizeAway(factorial(input));
  });
}

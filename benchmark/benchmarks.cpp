#define ANKERL_NANOBENCH_IMPLEMENT
#include <nanobench.h>

#include "benchmarks.hpp"

#include <iostream>

int main()
{
  ankerl::nanobench::Bench bench;
  bench.output(&std::cerr);// the table is for people; stdout is for tools
  bench.relative(false);

  bench_sample_library(bench);

  ankerl::nanobench::render(ankerl::nanobench::templates::json(), bench, std::cout);
  return 0;
}

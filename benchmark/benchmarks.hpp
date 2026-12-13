#ifndef BENCHMARKS_HPP
#define BENCHMARKS_HPP

namespace ankerl::nanobench {
class Bench;
}

// One function per source unit, each in its own <unit>_bench.cpp, called from main.
void bench_sample_library(ankerl::nanobench::Bench &bench);

#endif

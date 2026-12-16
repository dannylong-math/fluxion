#include <nanobench.h>

#include <fluxion/number.hpp>

#include "benchmarks.hpp"

void bench_number(ankerl::nanobench::Bench &bench)
{
  // Inputs go through doNotOptimizeAway so the compiler cannot fold the call
  // into a constant; results too, so it cannot drop the call.
  auto lhs = fluxion::Number{ 5 } / fluxion::Number{ 6 };
  auto rhs = fluxion::Number{ 3 } / fluxion::Number{ 10 };
  bench.run("fluxion::Number::operator+/fractions", [&] {
    ankerl::nanobench::doNotOptimizeAway(lhs);
    ankerl::nanobench::doNotOptimizeAway(rhs);
    ankerl::nanobench::doNotOptimizeAway(lhs + rhs);
  });
  bench.run("fluxion::Number::operator*/fractions", [&] {
    ankerl::nanobench::doNotOptimizeAway(lhs);
    ankerl::nanobench::doNotOptimizeAway(rhs);
    ankerl::nanobench::doNotOptimizeAway(lhs * rhs);
  });
}

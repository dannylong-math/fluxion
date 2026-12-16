// Checks the build rules, not the library: the constant evaluation below takes
// more steps than Clang and clang-tidy allow by default (2^20), and stays
// within GCC's default limits (2^18 iterations per loop, 2^25 operations in
// total). If fluxion_CONSTEXPR_STEPS (cmake/StaticAnalyzers.cmake) does not
// reach clang-tidy, the strict GCC build fails on this file. The Clang build
// does not: there clang-tidy also reads the limit from the target's flags.
#include <boost/ut.hpp>

#include <algorithm>

#include "../static_expect.hpp"

namespace build_rules {
// Length of the Collatz sequence from `value` down to 1.
[[nodiscard]] constexpr int collatz_steps(unsigned value) noexcept
{
  int steps = 0;
  while (value != 1U) {
    value = value % 2U == 0U ? value / 2U : (3U * value) + 1U;
    ++steps;
  }
  return steps;
}

// Longest such sequence for a start below `limit`.
[[nodiscard]] constexpr int longest_collatz(unsigned limit) noexcept
{
  int longest = 0;
  for (unsigned start = 1U; start < limit; ++start) { longest = std::max(longest, collatz_steps(start)); }
  return longest;
}
}// namespace build_rules

namespace {
using namespace boost::ut;

const suite<"constexpr_steps_constexpr"> constexpr_steps_constexpr_suite = [] {
  tag("fn:build_rules::collatz_steps") / "a short sequence"_test = [] {
    STATIC_EXPECT(build_rules::collatz_steps(1U) == 0);
    STATIC_EXPECT(build_rules::collatz_steps(6U) == 8);
  };

  // About 850,000 iterations in total; the longest sequence starts at 6171.
  tag("fn:build_rules::longest_collatz") / "more steps than Clang's default limit"_test = [] {
    STATIC_EXPECT(build_rules::longest_collatz(10'000U) == 261);
  };
};
}// namespace

#ifndef STATIC_EXPECT_HPP
#define STATIC_EXPECT_HPP

#include <boost/ut.hpp>

// STATIC_EXPECT(condition) checks `condition` at compile time and also counts
// it as a passed assertion when the test runs.
//
// When RELAXED_CONSTEXPR_TESTS is defined (the relaxed_constexpr_tests
// target) the compile-time check is dropped: a failing test then builds,
// reports the failing line when run, and can be stepped through in a debugger.

// NOLINTBEGIN(cppcoreguidelines-macro-usage,cppcoreguidelines-avoid-do-while)
#ifdef RELAXED_CONSTEXPR_TESTS
#define STATIC_EXPECT(...) ::boost::ut::expect((__VA_ARGS__))
#else
#define STATIC_EXPECT(...)        \
  do {                            \
    static_assert((__VA_ARGS__)); \
    ::boost::ut::expect(true);    \
  } while (false)
#endif
// NOLINTEND(cppcoreguidelines-macro-usage,cppcoreguidelines-avoid-do-while)

#endif

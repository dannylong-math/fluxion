#include <boost/ut.hpp>

#include <myproject/sample_library.hpp>

#include "../static_expect.hpp"

namespace {
using namespace boost::ut;

// Built twice: as constexpr_tests (STATIC_EXPECT is a static_assert) and as
// relaxed_constexpr_tests (checked at run time, so a failure can be debugged).
const suite<"sample_library_constexpr"> sample_library_constexpr_suite = [] {
  tag("fn:factorial_constexpr") / "factorials are computed at compile time"_test = [] {
    STATIC_EXPECT(factorial_constexpr(0) == 1);
    STATIC_EXPECT(factorial_constexpr(1) == 1);
    STATIC_EXPECT(factorial_constexpr(2) == 2);
    STATIC_EXPECT(factorial_constexpr(3) == 6);
    STATIC_EXPECT(factorial_constexpr(10) == 3628800);
  };
};
}// namespace

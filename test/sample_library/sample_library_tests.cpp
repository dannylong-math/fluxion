#include <boost/ut.hpp>

#include <fluxion/sample_library.hpp>

// Its own block: clang-format sorts includes within a block, and the order
// of these two would change with the project's name.
#include <internal_use_only/config.hpp>

#include <array>

namespace {
using namespace boost::ut;

// One suite per source unit; every test case is tagged with the function it tests.
const suite<"sample_library"> sample_library_suite = [] {
  tag("fn:factorial") / "small inputs"_test = [] {
    expect(factorial(0) == 1_i);
    expect(factorial(1) == 1_i);
    expect(factorial(2) == 2_i);
    expect(factorial(3) == 6_i);
  };

  // Test inputs are named constants: the tables of values a test runs over.
  constexpr std::array inputs{ 0, 1, 5, 10, 12 };
  tag("fn:factorial") / "matches the constexpr version"_test = [](int input) {
    expect(factorial(input) == factorial_constexpr(input)) << "input=" << input;
  } | inputs;

  "project version is configured"_test = [] { expect(not fluxion::cmake::project_version.empty()); };
};
}// namespace

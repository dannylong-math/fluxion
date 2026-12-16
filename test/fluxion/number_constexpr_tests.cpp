#include <boost/ut.hpp>

#include <fluxion/number.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstdint>
#include <functional>
#include <limits>
#include <span>

#include "../static_expect.hpp"

namespace number_tests {
using fluxion::Number;

// The fraction numerator/denominator, made the way users make one.
[[nodiscard]] constexpr Number fraction(std::int64_t numerator, std::int64_t denominator)
{ return Number{ numerator } / Number{ denominator }; }

// A number with the numerator and denominator that it should have.
struct Parts
{
  Number number;
  std::int64_t numerator;
  std::int64_t denominator;
};

[[nodiscard]] constexpr bool all_have_their_parts(std::span<const Parts> cases)
{
  return std::ranges::all_of(cases, [](const Parts &parts) {
    return parts.number.is_exact() && parts.number.numerator() == parts.numerator
           && parts.number.denominator() == parts.denominator;
  });
}

// Two numbers with the result that an operation on them should have.
struct Case
{
  Number lhs;
  Number rhs;
  Number want;
};

template<class Operation>
[[nodiscard]] constexpr bool all_give_the_result(std::span<const Case> cases, Operation operation)
{
  return std::ranges::all_of(
    cases, [operation](const Case &item) { return operation(item.lhs, item.rhs) == item.want; });
}

// 1/3 has no exact value in any precision, so it shows that each one is
// rounded on its own.
template<std::floating_point T>
constexpr bool converts_to = fraction(-1, 3).to<T>() == T{ -1 } / T{ 3 } && Number{ 0.5 }.to<T>() == T{ 0.5 };

template<class... Types> constexpr bool none_make_a_number = (!std::constructible_from<Number, Types> && ...);
template<class... Types> constexpr bool none_convert_implicitly = (!std::convertible_to<Types, Number> && ...);
}// namespace number_tests

namespace {
using namespace boost::ut;
using fluxion::Number;
using number_tests::all_give_the_result;
using number_tests::all_have_their_parts;
using number_tests::Case;
using number_tests::fraction;
using number_tests::Parts;

constexpr std::int64_t largest = std::numeric_limits<std::int64_t>::max();
constexpr double half = 0.5;
constexpr float half_float = 0.5F;

// Numbers that are not exact. All of them are sums of powers of two, so that
// arithmetic on them does not round.
constexpr Number double_quarter{ 0.25 };
constexpr Number double_half{ half };
constexpr Number double_three_quarters{ 0.75 };
constexpr Number double_one{ 1.0 };
constexpr Number double_two{ 2.0 };

// The cases are in tables because every STATIC_EXPECT adds to the cognitive
// complexity of the suite, which clang-tidy limits.
const suite<"number_constexpr"> number_constexpr_suite = [] {
  tag("fn:fluxion::Number::Number") / tag("fn:fluxion::Number::numerator") / tag("fn:fluxion::Number::denominator")
    / "integers are exact"_test = [] {
    static constexpr std::array cases{
      Parts{ .number = Number{}, .numerator = 0, .denominator = 1 },
      Parts{ .number = Number{ -7 }, .numerator = -7, .denominator = 1 },
      Parts{ .number = Number{ 7U }, .numerator = 7, .denominator = 1 },
      Parts{ .number = Number{ largest }, .numerator = largest, .denominator = 1 },
      Parts{ .number = Number{ -largest }, .numerator = -largest, .denominator = 1 },
      Parts{ .number = Number{ static_cast<std::uint64_t>(largest) }, .numerator = largest, .denominator = 1 },
    };
    STATIC_EXPECT(all_have_their_parts(cases));
  };

  tag("fn:fluxion::Number::Number") / tag("fn:fluxion::Number::is_exact") / "floating-point values are not exact"_test =
    [] { STATIC_EXPECT(not double_two.is_exact() and Number{ half_float } == double_half); };

  tag("fn:fluxion::Number::Number") / "only numbers convert, and only explicitly"_test = [] {
    STATIC_EXPECT(number_tests::none_make_a_number<bool, char, wchar_t, char8_t, char16_t, char32_t>
                  and number_tests::none_convert_implicitly<int, double>);
  };

  tag("fn:fluxion::Number::to") / "converts to each precision"_test = [] {
    STATIC_EXPECT(number_tests::converts_to<float> and number_tests::converts_to<double>
                  and number_tests::converts_to<long double>);
  };

  tag("fn:fluxion::Number::operator==") / "numbers of different value or kind differ"_test = [] {
    static constexpr std::array cases{
      Case{ .lhs = fraction(1, 2), .rhs = fraction(1, 3), .want = {} },
      Case{ .lhs = fraction(1, 2), .rhs = fraction(3, 2), .want = {} },
      Case{ .lhs = double_half, .rhs = double_quarter, .want = {} },
      Case{ .lhs = Number{ 2 }, .rhs = double_two, .want = {} },
      Case{ .lhs = Number{ 0 }, .rhs = Number{ 0.0 }, .want = {} },
    };
    STATIC_EXPECT(std::ranges::none_of(cases, [](const Case &item) { return item.lhs == item.rhs; }));
  };

  tag("fn:fluxion::Number::operator/") / "dividing integers gives a fraction in lowest terms"_test = [] {
    static constexpr std::array cases{
      Parts{ .number = Number{ 1 } / Number{ 3 }, .numerator = 1, .denominator = 3 },
      Parts{ .number = Number{ 6 } / Number{ 3 }, .numerator = 2, .denominator = 1 },
      Parts{ .number = Number{ 2 } / Number{ -4 }, .numerator = -1, .denominator = 2 },
      Parts{ .number = Number{ 0 } / Number{ -4 }, .numerator = 0, .denominator = 1 },
      Parts{ .number = fraction(2, 3) / fraction(-4, 9), .numerator = -3, .denominator = 2 },
    };
    STATIC_EXPECT(all_have_their_parts(cases));
  };

  tag("fn:fluxion::Number::operator-") / "negation and subtraction"_test = [] {
    static constexpr std::array negated{
      Case{ .lhs = fraction(2, 3), .rhs = {}, .want = fraction(-2, 3) },
      Case{ .lhs = Number{ largest }, .rhs = {}, .want = Number{ -largest } },
      Case{ .lhs = double_half, .rhs = {}, .want = Number{ -half } },
    };
    static constexpr std::array differences{
      Case{ .lhs = fraction(1, 2), .rhs = fraction(1, 3), .want = fraction(1, 6) },
      Case{ .lhs = fraction(5, 7), .rhs = fraction(5, 7), .want = Number{ 0 } },
      Case{ .lhs = Number{ 1 }, .rhs = double_quarter, .want = double_three_quarters },
    };
    STATIC_EXPECT(std::ranges::all_of(negated, [](const Case &item) { return -item.lhs == item.want; })
                  and all_give_the_result(differences, std::minus{}));
  };

  tag("fn:fluxion::Number::operator+") / "sums"_test = [] {
    static constexpr std::array cases{
      Case{ .lhs = Number{ 2 }, .rhs = Number{ 3 }, .want = Number{ 5 } },
      Case{ .lhs = fraction(1, 2), .rhs = fraction(1, 3), .want = fraction(5, 6) },
      Case{ .lhs = fraction(1, 6), .rhs = fraction(1, 10), .want = fraction(4, 15) },
      Case{ .lhs = fraction(1, 6), .rhs = fraction(1, 3), .want = fraction(1, 2) },
      Case{ .lhs = Number{ 0 }, .rhs = fraction(-3, 4), .want = fraction(-3, 4) },
      // At the limit, but not over it
      Case{ .lhs = Number{ largest - 1 }, .rhs = Number{ 1 }, .want = Number{ largest } },
      Case{ .lhs = Number{ 1 - largest }, .rhs = Number{ -1 }, .want = Number{ -largest } },
      Case{ .lhs = fraction(1, largest), .rhs = fraction(1, largest), .want = fraction(2, largest) },
      // One double makes the result a double
      Case{ .lhs = fraction(1, 2), .rhs = double_quarter, .want = double_three_quarters },
      Case{ .lhs = double_quarter, .rhs = fraction(1, 2), .want = double_three_quarters },
    };
    STATIC_EXPECT(all_give_the_result(cases, std::plus{}));
  };

  tag("fn:fluxion::Number::operator*") / "products"_test = [] {
    static constexpr std::array cases{
      Case{ .lhs = fraction(2, 3), .rhs = fraction(9, 4), .want = fraction(3, 2) },
      Case{ .lhs = fraction(-2, 3), .rhs = fraction(3, 2), .want = Number{ -1 } },
      Case{ .lhs = fraction(-2, 3), .rhs = fraction(-5, 7), .want = fraction(10, 21) },
      Case{ .lhs = Number{ 0 }, .rhs = fraction(5, 7), .want = Number{ 0 } },
      Case{ .lhs = fraction(5, 7), .rhs = Number{ 0 }, .want = Number{ 0 } },
      // At the limit, but not over it
      Case{ .lhs = Number{ largest }, .rhs = Number{ -1 }, .want = Number{ -largest } },
      Case{ .lhs = fraction(largest, 2), .rhs = fraction(2, largest), .want = Number{ 1 } },
      // One double makes the result a double
      Case{ .lhs = fraction(1, 2), .rhs = double_two, .want = double_one },
      Case{ .lhs = double_two, .rhs = fraction(1, 2), .want = double_one },
    };
    STATIC_EXPECT(all_give_the_result(cases, std::multiplies{}));
  };

  tag("fn:fluxion::Number::operator/") / "quotients"_test = [] {
    static constexpr std::array cases{
      Case{ .lhs = fraction(5, 6), .rhs = fraction(10, 9), .want = fraction(3, 4) },
      Case{ .lhs = fraction(5, 6), .rhs = fraction(-10, 9), .want = fraction(-3, 4) },
      Case{ .lhs = Number{ -largest }, .rhs = Number{ -largest }, .want = Number{ 1 } },
      // One double makes the result a double
      Case{ .lhs = Number{ 1 }, .rhs = double_two, .want = double_half },
      Case{ .lhs = double_one, .rhs = Number{ 4 }, .want = double_quarter },
    };
    STATIC_EXPECT(all_give_the_result(cases, std::divides{}));
  };
};
}// namespace

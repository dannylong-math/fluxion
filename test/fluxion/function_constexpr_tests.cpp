#include <boost/ut.hpp>

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/number.hpp>
#include <fluxion/options.hpp>

#include <complex>
#include <concepts>
#include <cstdint>
#include <limits>
#include <string_view>
#include <type_traits>
#include <valarray>

// The compiler defines these macros if it has the extended floating-point types
#if defined(__STDCPP_FLOAT16_T__) && defined(__STDCPP_BFLOAT16_T__) && defined(__STDCPP_FLOAT32_T__) \
  && defined(__STDCPP_FLOAT64_T__) && defined(__STDCPP_FLOAT128_T__)
#define FLUXION_TEST_EXTENDED_FLOATS
#include <stdfloat>
#endif

#include "../static_expect.hpp"
#include "any_order.hpp"

// These tests check which calls compile and the type they return, without
// making one.
namespace function_tests {
using fluxion::Expr;
using fluxion::Number;

constexpr auto product = fluxion::function([](Expr lhs, Expr rhs) { return lhs * rhs; });
constexpr auto constant = fluxion::function([](Expr) { return 2; });

template<class Function, class... Args> constexpr bool rejects = !std::invocable<const Function &, Args...>;

template<class Result, class Function, class... Args>
constexpr bool gives = std::same_as<std::invoke_result_t<const Function &, Args...>, Result>;

using Product = decltype(product);
using Constant = decltype(constant);
using Sum = decltype(fluxion::function([](Expr x, Expr y, Expr z) { return x + y + z; }));

// Lambdas, for the rules that function() checks
constexpr auto valid = [](Expr x, const Expr &y) { return x * y; };
constexpr auto static_call = [](Expr x) static noexcept { return x; };
constexpr auto with_default = [](Expr x, Expr = Expr{}) { return x; };
constexpr auto capturing = [factor = 2](Expr x) { return factor * x; };
constexpr auto generic = [](auto x) { return x; };
constexpr auto variadic = [](std::same_as<Expr> auto... terms) { return (terms + ...); };
constexpr auto changing = [](Expr x) mutable { return x; };
constexpr auto no_parameters = [] { return Expr{ 1 } / 3; };
constexpr auto takes_double = [](double x) { return x; };
constexpr auto returns_text = [](Expr) { return std::string_view{ "no formula" }; };
constexpr auto returns_nothing = [](Expr) {};

using WithDefault = decltype(fluxion::function(with_default));

// A number type of an application, which does not convert from other numbers
template<std::floating_point Held> class Wrapped
{
public:
  explicit constexpr Wrapped(Held value) : value_{ value } {}

  friend constexpr Wrapped operator-(const Wrapped &x) { return Wrapped{ -x.value_ }; }
  friend constexpr Wrapped operator+(const Wrapped &lhs, const Wrapped &rhs)
  { return Wrapped{ lhs.value_ + rhs.value_ }; }
  friend constexpr Wrapped operator-(const Wrapped &lhs, const Wrapped &rhs)
  { return Wrapped{ lhs.value_ - rhs.value_ }; }
  friend constexpr Wrapped operator*(const Wrapped &lhs, const Wrapped &rhs)
  { return Wrapped{ lhs.value_ * rhs.value_ }; }
  friend constexpr Wrapped operator/(const Wrapped &lhs, const Wrapped &rhs)
  { return Wrapped{ lhs.value_ / rhs.value_ }; }

private:
  Held value_;
};

// Has all operators, but a constant would set only its first member
struct Pair
{
  double first = 0.0;
  double second = 0.0;

  friend constexpr Pair operator-(const Pair &x) { return { .first = -x.first, .second = -x.second }; }
  friend constexpr Pair operator+(const Pair &lhs, const Pair &rhs)
  { return { .first = lhs.first + rhs.first, .second = lhs.second + rhs.second }; }
  friend constexpr Pair operator-(const Pair &lhs, const Pair &rhs)
  { return { .first = lhs.first - rhs.first, .second = lhs.second - rhs.second }; }
  friend constexpr Pair operator*(const Pair &lhs, const Pair &rhs)
  { return { .first = lhs.first * rhs.first, .second = lhs.second * rhs.second }; }
  friend constexpr Pair operator/(const Pair &lhs, const Pair &rhs)
  { return { .first = lhs.first / rhs.first, .second = lhs.second / rhs.second }; }
};

// An integer of an application, which drops the fraction of a float like those of big-integer libraries
class BigInteger
{
public:
  explicit constexpr BigInteger(std::int64_t value) : value_{ value } {}
  explicit constexpr BigInteger(std::floating_point auto value) : value_{ static_cast<std::int64_t>(value) } {}

  friend constexpr BigInteger operator-(const BigInteger &x) { return BigInteger{ -x.value_ }; }
  friend constexpr BigInteger operator+(const BigInteger &lhs, const BigInteger &rhs)
  { return BigInteger{ lhs.value_ + rhs.value_ }; }
  friend constexpr BigInteger operator-(const BigInteger &lhs, const BigInteger &rhs)
  { return BigInteger{ lhs.value_ - rhs.value_ }; }
  friend constexpr BigInteger operator*(const BigInteger &lhs, const BigInteger &rhs)
  { return BigInteger{ lhs.value_ * rhs.value_ }; }
  friend constexpr BigInteger operator/(const BigInteger &lhs, const BigInteger &rhs)
  { return BigInteger{ lhs.value_ / rhs.value_ }; }

private:
  std::int64_t value_;
};

template<class T, class Constant>
constexpr bool converts_constants_from = std::same_as<fluxion::detail::ConstantType<T>, Constant>;

constexpr fluxion::Options small_options{ .scratch_limit = 1024 };
constexpr auto small_product = fluxion::function<small_options>([](Expr lhs, Expr rhs) { return lhs * rhs; });
using SmallProduct = decltype(small_product);
}// namespace function_tests

template<> class std::numeric_limits<function_tests::BigInteger> : public std::numeric_limits<std::int64_t>
{
};

namespace {
using namespace boost::ut;
using namespace function_tests;

const suite<"function_constexpr_types"> function_types_suite = [] {
  tag("fn:fluxion::function") / "a function holds no data"_test = [] {
    STATIC_EXPECT(std::is_empty_v<Product>);
    STATIC_EXPECT(std::is_trivially_copyable_v<Product>);
  };

  tag("fn:fluxion::Function::operator()") / "numbers are computed in the type that holds them all"_test = [] {
    STATIC_EXPECT(gives<double, Product, double, double>);
    STATIC_EXPECT(gives<double, Product, float, double>);
    STATIC_EXPECT(gives<long double, Product, long double, double>);
    STATIC_EXPECT(gives<std::complex<double>, Product, std::complex<double>, double>);
  };

  tag("fn:fluxion::Function::operator()") / "an integer adapts to the other arguments"_test = [] {
    STATIC_EXPECT(gives<float, Product, int, float>);
    STATIC_EXPECT(gives<std::complex<double>, Product, int, std::complex<double>>);
    STATIC_EXPECT(gives<double, Product, int, int>);
  };

  tag("fn:fluxion::Function::operator()") / "a mix that loses precision is rejected"_test = [] {
    STATIC_EXPECT(rejects<Product, std::complex<float>, double>);
    STATIC_EXPECT(gives<std::complex<float>, Product, std::complex<float>, float>);
  };
};

const suite<"function_constexpr_order"> function_order_suite = [] {
  tag("fn:fluxion::Function::operator()") / "the order of the arguments does not matter"_test = [] {
    STATIC_EXPECT(gives_in_any_order<long double, Sum, float, double, long double>);
    STATIC_EXPECT(gives_in_any_order<std::complex<double>, Sum, std::complex<double>, std::complex<float>, double>);
    STATIC_EXPECT(gives_in_any_order<std::complex<double>, Sum, std::complex<double>, float, long>);
    STATIC_EXPECT(rejects_in_any_order<Sum, std::complex<float>, float, double>);
  };
};

const suite<"function_constexpr_arguments"> function_arguments_suite = [] {
  tag("fn:fluxion::Function::operator()") / "one expression makes the result an expression"_test = [] {
    STATIC_EXPECT(gives<Expr, Product, Expr, Expr>);
    STATIC_EXPECT(gives<Expr, Product, Expr, int>);
    STATIC_EXPECT(gives<Expr, Product, Number, Expr>);
  };

  tag("fn:fluxion::Function::operator()") / "the number of arguments has to match"_test = [] {
    STATIC_EXPECT(rejects<Product, double>);
    STATIC_EXPECT(rejects<Product, double, double, double>);
    STATIC_EXPECT(rejects<Product, Expr>);
  };

  tag("fn:fluxion::Function::operator()") / "other types are rejected"_test = [] {
    STATIC_EXPECT(rejects<Product, bool, double>);
    STATIC_EXPECT(rejects<Product, char, Expr>);
    STATIC_EXPECT(rejects<Product, Number, Number>);
  };

  tag("fn:fluxion::Function::operator()") / "a lambda returns an expression or a number"_test = [] {
    STATIC_EXPECT(gives<float, Constant, float>);
    STATIC_EXPECT(gives<Expr, Constant, Expr>);
  };
};

const suite<"function_constexpr_numbers"> function_numbers_suite = [] {
  tag("fn:fluxion::Function::operator()") / "a type made from integers is not a number to compute in"_test = [] {
    STATIC_EXPECT(!fluxion::evaluation_number<int>);
    STATIC_EXPECT(!fluxion::evaluation_number<std::complex<int>>);
    STATIC_EXPECT(rejects<Product, std::complex<int>, std::complex<int>>);
    STATIC_EXPECT(rejects<Product, std::complex<int>, int>);
  };
};

const suite<"function_constexpr_custom_numbers"> function_custom_numbers_suite = [] {
  using Number64 = Wrapped<double>;

  tag("fn:fluxion::Function::operator()")
    / "a number type of an application may have an explicit constructor"_test = [] {
    STATIC_EXPECT(gives<Number64, Product, Number64, Number64>);
    STATIC_EXPECT(gives<Number64, Product, long, Number64>);
    STATIC_EXPECT(rejects<Product, Number64, double>);
  };

  tag("fn:fluxion::Function::operator()") / "a type that holds several values is not a number"_test = [] {
    STATIC_EXPECT(!fluxion::evaluation_number<Pair>);
    STATIC_EXPECT(!fluxion::evaluation_number<std::valarray<double>>);
  };

  tag("fn:fluxion::detail::ConstantType") / "constants keep the digits that the number type holds"_test = [] {
    STATIC_EXPECT(converts_constants_from<float, float>);
    STATIC_EXPECT(converts_constants_from<double, double>);
    STATIC_EXPECT(converts_constants_from<long double, long double>);
    STATIC_EXPECT(converts_constants_from<std::complex<float>, float>);
    STATIC_EXPECT(converts_constants_from<std::complex<double>, double>);
    STATIC_EXPECT(converts_constants_from<Wrapped<float>, float>);
    STATIC_EXPECT(converts_constants_from<Number64, double>);
  };
};

const suite<"function_constexpr_fractions"> function_fractions_suite = [] {
  tag("fn:fluxion::detail::ConstantType") / "a class without a value_type divides fractions itself"_test = [] {
    STATIC_EXPECT(fluxion::detail::names_value_type<std::complex<double>>);
    STATIC_EXPECT(!fluxion::detail::names_value_type<Wrapped<double>>);
  };
};

const suite<"function_constexpr_integer_classes"> function_integer_classes_suite = [] {
  tag("fn:fluxion::Function::operator()") / "an integer class is not a number to compute in"_test = [] {
    STATIC_EXPECT(fluxion::detail::holds<BigInteger, float>);
    STATIC_EXPECT(!fluxion::evaluation_number<BigInteger>);
    STATIC_EXPECT(rejects<Product, BigInteger, BigInteger>);
    STATIC_EXPECT(rejects<Product, BigInteger, double>);
  };
};

#ifdef FLUXION_TEST_EXTENDED_FLOATS
const suite<"function_constexpr_extended_floats"> function_extended_floats_suite = [] {
  tag("fn:fluxion::Function::operator()") / "every extended floating-point type is a number to compute in"_test = [] {
    STATIC_EXPECT(gives<std::float16_t, Product, std::float16_t, std::float16_t>);
    STATIC_EXPECT(gives<std::bfloat16_t, Product, std::bfloat16_t, int>);
    STATIC_EXPECT(gives<std::float32_t, Product, std::float32_t, std::float32_t>);
    STATIC_EXPECT(gives<std::float64_t, Product, int, std::float64_t>);
    STATIC_EXPECT(gives<std::float128_t, Product, std::float128_t, std::float128_t>);
  };

  tag("fn:fluxion::Function::operator()") / "an extended type mixes with the standard ones"_test = [] {
    STATIC_EXPECT(gives<std::float64_t, Product, std::float64_t, double>);
    STATIC_EXPECT(gives<std::float64_t, Product, float, std::float64_t>);
    STATIC_EXPECT(gives<long double, Product, std::float64_t, long double>);
    STATIC_EXPECT(gives<std::float32_t, Product, std::float32_t, float>);
    STATIC_EXPECT(gives<double, Product, std::float16_t, double>);
    STATIC_EXPECT(rejects<Product, std::float16_t, std::bfloat16_t>);
  };

  tag("fn:fluxion::Function::operator()") / "extended types mix in any order"_test = [] {
    STATIC_EXPECT(gives_in_any_order<double, Sum, std::float16_t, std::bfloat16_t, double>);
    STATIC_EXPECT(gives_in_any_order<std::float64_t, Sum, double, std::float64_t, std::float32_t>);
    STATIC_EXPECT(rejects_in_any_order<Sum, std::float16_t, std::bfloat16_t, int>);
  };
};

const suite<"function_constexpr_extended_complex"> function_extended_complex_suite = [] {
  tag("fn:fluxion::Function::operator()") / "a complex number mixes with extended types that it holds"_test = [] {
    STATIC_EXPECT(gives<std::complex<double>, Product, std::complex<double>, std::float64_t>);
    STATIC_EXPECT(gives<std::complex<std::float64_t>, Product, std::complex<std::float64_t>, double>);
    STATIC_EXPECT(rejects<Product, std::complex<float>, std::float64_t>);
    STATIC_EXPECT(rejects<Product, std::complex<double>, std::float128_t>);
    STATIC_EXPECT(rejects<Product, std::complex<std::float16_t>, float>);
  };

  tag("fn:fluxion::Function::operator()") / "two classes that convert to each other are rejected"_test = [] {
    STATIC_EXPECT(std::convertible_to<std::complex<double>, std::complex<std::float64_t>>);
    STATIC_EXPECT(std::convertible_to<std::complex<std::float64_t>, std::complex<double>>);
    STATIC_EXPECT(rejects_in_any_order<Sum, std::complex<double>, std::complex<std::float64_t>, int>);
  };

  tag("fn:fluxion::detail::ConstantType") / "constants keep the digits of an extended type"_test = [] {
    STATIC_EXPECT(converts_constants_from<std::float16_t, std::float16_t>);
    STATIC_EXPECT(converts_constants_from<std::float64_t, std::float64_t>);
    STATIC_EXPECT(converts_constants_from<std::float128_t, std::float128_t>);
    STATIC_EXPECT(converts_constants_from<std::complex<std::float16_t>, std::float16_t>);
    STATIC_EXPECT(converts_constants_from<std::complex<std::float64_t>, std::float64_t>);
  };
};
#endif

const suite<"function_constexpr_options"> function_options_suite = [] {
  tag("fn:fluxion::function") / "options are optional and part of the type"_test = [] {
    STATIC_EXPECT(
      std::same_as<decltype(fluxion::function<fluxion::Options{}>(valid)), decltype(fluxion::function(valid))>);
    STATIC_EXPECT(!std::same_as<decltype(fluxion::function<small_options>(valid)), decltype(fluxion::function(valid))>);
  };

  tag("fn:fluxion::Function::operator()") / "a function with options is called like any other"_test = [] {
    STATIC_EXPECT(std::is_empty_v<SmallProduct>);
    STATIC_EXPECT(gives<double, SmallProduct, double, double>);
    STATIC_EXPECT(gives<Expr, SmallProduct, Expr, double>);
  };
};

// Breaking a rule is a static_assert in Function, so the tests check its condition
const suite<"function_constexpr_rules"> function_rules_suite = [] {
  using namespace fluxion::detail;

  tag("fn:fluxion::function") / "a lambda over expressions is a formula"_test = [] {
    STATIC_EXPECT(captureless<decltype(valid)>);
    STATIC_EXPECT(takes_arguments<decltype(valid), 2>);
    STATIC_EXPECT(takes_symbols<decltype(valid)>);
    STATIC_EXPECT(returns_formula<decltype(valid)>);
    STATIC_EXPECT(takes_arguments<decltype(static_call), 1>);
    STATIC_EXPECT(takes_symbols<decltype(static_call)>);
    STATIC_EXPECT(returns_formula<decltype(static_call)>);
  };

  tag("fn:fluxion::function") / "captures are rejected"_test = [] { STATIC_EXPECT(!captureless<decltype(capturing)>); };

  tag("fn:fluxion::function") / "the parameters have to be written out"_test = [] {
    STATIC_EXPECT(!fixed_parameters<decltype(generic)>);
    STATIC_EXPECT(!fixed_parameters<decltype(variadic)>);
    STATIC_EXPECT(!fixed_parameters<decltype(changing)>);
  };
};

const suite<"function_constexpr_signature"> function_signature_suite = [] {
  using namespace fluxion::detail;

  tag("fn:fluxion::function") / "a lambda without parameters is recognized"_test = [] {
    STATIC_EXPECT(takes_arguments<decltype(no_parameters), 0>);
    STATIC_EXPECT(!takes_arguments<decltype(valid), 0>);
  };

  tag("fn:fluxion::function") / "other parameters and results are rejected"_test = [] {
    STATIC_EXPECT(!takes_symbols<decltype(takes_double)>);
    STATIC_EXPECT(!returns_formula<decltype(returns_text)>);
    STATIC_EXPECT(!returns_formula<decltype(returns_nothing)>);
  };

  tag("fn:fluxion::Function::operator()") / "a default argument is not used"_test = [] {
    STATIC_EXPECT(rejects<WithDefault, double>);
    STATIC_EXPECT(gives<double, WithDefault, double, double>);
  };
};
}// namespace

#include <boost/ut.hpp>

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/number.hpp>

#include <complex>
#include <concepts>
#include <string_view>
#include <type_traits>

#include "../static_expect.hpp"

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
}// namespace function_tests

namespace {
using namespace boost::ut;
using namespace function_tests;

const suite<"function_constexpr_types"> function_types_suite = [] {
  tag("fn:fluxion::function") / "a function holds no data"_test = [] {
    STATIC_EXPECT(std::is_empty_v<Product>);
    STATIC_EXPECT(std::is_trivially_copyable_v<Product>);
  };

  tag("fn:fluxion::Function::operator()") / "numbers are computed in their common type"_test = [] {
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

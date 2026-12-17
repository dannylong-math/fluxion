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
constexpr auto text = fluxion::function([](Expr) { return std::string_view{ "no formula" }; });

template<class Function, class... Args> constexpr bool rejects = !std::invocable<const Function &, Args...>;

template<class Result, class Function, class... Args>
constexpr bool gives = std::same_as<std::invoke_result_t<const Function &, Args...>, Result>;

using Product = decltype(product);
using Constant = decltype(constant);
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
    STATIC_EXPECT(rejects<decltype(text), double>);
  };
};
}// namespace

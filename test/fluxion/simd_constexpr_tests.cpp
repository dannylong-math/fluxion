#include <boost/ut.hpp>

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>

#include <concepts>
#include <type_traits>

#include "../static_expect.hpp"
#include "simd_types.hpp"

// These tests check which calls compile and the type they return, without
// making one.
namespace simd_tests {
using fluxion::Expr;

constexpr auto product = fluxion::function([](Expr lhs, Expr rhs) { return lhs * rhs; });
using Product = decltype(product);

template<class... Args> constexpr bool rejects = !std::invocable<const Product &, Args...>;

template<class Result, class... Args>
constexpr bool gives = std::same_as<std::invoke_result_t<const Product &, Args...>, Result>;
}// namespace simd_tests

namespace {
using namespace boost::ut;
using namespace simd_tests;

const suite<"simd_constexpr"> simd_constexpr_suite = [] {
  tag("fn:fluxion::Function::operator()") / "SIMD numbers mix with numbers that they hold"_test = [] {
    STATIC_EXPECT(gives<Doubles, Doubles, Doubles>);
    STATIC_EXPECT(gives<Doubles, Doubles, double>);
    STATIC_EXPECT(gives<Doubles, float, Doubles>);
    STATIC_EXPECT(gives<Singles, Singles, float>);
    STATIC_EXPECT(rejects<Singles, double>);
    STATIC_EXPECT(rejects<Singles, Doubles>);
  };

  tag("fn:fluxion::Function::operator()") / "every integer type adapts to SIMD numbers"_test = [] {
    STATIC_EXPECT(gives<Doubles, Doubles, int>);
    STATIC_EXPECT(gives<Doubles, Doubles, long>);
    STATIC_EXPECT(gives<Doubles, unsigned long long, Doubles>);
    STATIC_EXPECT(gives<Singles, Singles, long>);
    STATIC_EXPECT(rejects<Doubles, bool>);
  };
};

const suite<"simd_constexpr_support"> simd_support_suite = [] {
  tag("fn:fluxion::detail::ConstantType") / "constants have the type of a lane"_test = [] {
    STATIC_EXPECT(std::same_as<fluxion::detail::ConstantType<Singles>, float>);
    STATIC_EXPECT(std::same_as<fluxion::detail::ConstantType<Doubles>, double>);
  };

  tag("fn:fluxion::detail::BuiltinMath::select") / "a comparison of SIMD numbers selects lanes"_test = [] {
    STATIC_EXPECT(selectable<Singles>);
    STATIC_EXPECT(selectable<Doubles>);
  };
};
}// namespace

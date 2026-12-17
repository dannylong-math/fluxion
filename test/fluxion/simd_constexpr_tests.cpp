#include <boost/ut.hpp>

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>

#include <concepts>
#include <type_traits>

#ifdef __STDCPP_FLOAT16_T__
#include <stdfloat>
#endif

#include "../static_expect.hpp"
#include "any_order.hpp"
#include "simd_types.hpp"

// These tests check which calls compile and the type they return, without
// making one.
namespace simd_tests {
using fluxion::Expr;

constexpr auto product = fluxion::function([](Expr lhs, Expr rhs) { return lhs * rhs; });
using Product = decltype(product);
using Sum = decltype(fluxion::function([](Expr x, Expr y, Expr z) { return x + y + z; }));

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

const suite<"simd_constexpr_order"> simd_order_suite = [] {
  tag("fn:fluxion::Function::operator()") / "SIMD numbers mix in any order"_test = [] {
    STATIC_EXPECT(gives_in_any_order<FourDoubles, Sum, FourDoubles, FourSingles, double>);
    STATIC_EXPECT(gives_in_any_order<FourDoubles, Sum, FourDoubles, FourSingles, long>);
    STATIC_EXPECT(rejects_in_any_order<Sum, FourSingles, FourSingles, double>);
    STATIC_EXPECT(rejects_in_any_order<Sum, Doubles, Singles, float>);
  };
};

#if defined(__STDCPP_FLOAT16_T__) && defined(__STDCPP_FLOAT32_T__) && defined(__STDCPP_FLOAT64_T__) \
  && defined(__STDCPP_FLOAT128_T__)
const suite<"simd_constexpr_extended_floats"> simd_extended_floats_suite = [] {
  tag("fn:fluxion::Function::operator()") / "SIMD numbers mix with extended types that they hold"_test = [] {
    STATIC_EXPECT(gives<Doubles, Doubles, std::float64_t>);
    STATIC_EXPECT(gives<Doubles, std::float32_t, Doubles>);
    STATIC_EXPECT(gives<Singles, Singles, std::float16_t>);
    STATIC_EXPECT(rejects<Singles, std::float64_t>);
    STATIC_EXPECT(rejects<std::float128_t, Doubles>);
  };

  tag("fn:fluxion::Function::operator()") / "SIMD numbers mix with extended types in any order"_test = [] {
    STATIC_EXPECT(gives_in_any_order<FourDoubles, Sum, FourDoubles, FourSingles, std::float64_t>);
    STATIC_EXPECT(gives_in_any_order<Doubles, Sum, Doubles, std::float64_t, double>);
    STATIC_EXPECT(rejects_in_any_order<Sum, FourSingles, std::float32_t, std::float64_t>);
  };
};
#endif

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

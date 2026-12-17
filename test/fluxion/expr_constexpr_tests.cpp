#include <boost/ut.hpp>

#include <fluxion/expr.hpp>
#include <fluxion/number.hpp>

#include <concepts>
#include <type_traits>

#include "../static_expect.hpp"

namespace {
using namespace boost::ut;
using fluxion::Expr;
using fluxion::Number;

const suite<"expr_constexpr"> expr_constexpr_suite = [] {
  // A constant can then be a constexpr variable, and a lambda can take an Expr by value
  tag("fn:fluxion::Expr::Expr") / "an expression owns nothing"_test = [] {
    STATIC_EXPECT(std::is_trivially_copyable_v<Expr>);
    STATIC_EXPECT(std::is_trivially_destructible_v<Expr>);
  };

  tag("fn:fluxion::Expr::Expr") / "a number converts only explicitly"_test = [] {
    STATIC_EXPECT(std::constructible_from<Expr, int>);
    STATIC_EXPECT(std::constructible_from<Expr, Number>);
    STATIC_EXPECT(!std::convertible_to<int, Expr>);
    STATIC_EXPECT(!std::convertible_to<double, Expr>);
    STATIC_EXPECT(!std::convertible_to<Number, Expr>);
  };
};
}// namespace

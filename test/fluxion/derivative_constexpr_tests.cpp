#include <boost/ut.hpp>

#include <fluxion/derivative.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/number.hpp>

#include "../static_expect.hpp"

// These tests check which calls compile, without making one.
namespace derivative_tests {
template<class Expression, class Variable>
concept differentiable = requires(Expression expression, Variable variable) { fluxion::diff(expression, variable); };
}// namespace derivative_tests

namespace {
using namespace boost::ut;
using derivative_tests::differentiable;
using fluxion::Expr;
using fluxion::Number;

const suite<"derivative_constexpr"> derivative_constexpr_suite = [] {
  tag("fn:fluxion::diff") / "an expression or a number can be differentiated"_test = [] {
    STATIC_EXPECT(differentiable<Expr, Expr>);
    STATIC_EXPECT(differentiable<int, Expr>);
    STATIC_EXPECT(differentiable<double, Expr>);
    STATIC_EXPECT(differentiable<Number, Expr>);
    STATIC_EXPECT(!differentiable<bool, Expr>);
  };

  tag("fn:fluxion::diff") / "the variable is an expression"_test = [] {
    STATIC_EXPECT(!differentiable<Expr, int>);
    STATIC_EXPECT(!differentiable<int, int>);
  };
};
}// namespace

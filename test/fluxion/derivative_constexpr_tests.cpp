#include <boost/ut.hpp>

#include <fluxion/derivative.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/indexed.hpp>
#include <fluxion/number.hpp>

#include <concepts>

#include "../static_expect.hpp"

// These tests check which calls compile, without making one.
namespace derivative_tests {
template<class Expression, class Variable>
concept differentiable = requires(Expression expression, Variable variable) { fluxion::diff(expression, variable); };

template<class Expression, class Variable, class Result>
concept has_gradient = requires(Expression expression, Variable variable) {
  { gradient(expression, variable) } -> std::same_as<Result>;
};

template<class Vector, class Variable, class Result>
concept has_jacobian = requires(Vector vector, Variable variable) {
  { jacobian(vector, variable) } -> std::same_as<Result>;
};

template<class Expression, class Variable, class Result>
concept has_hessian = requires(Expression expression, Variable variable) {
  { hessian(expression, variable) } -> std::same_as<Result>;
};
}// namespace derivative_tests

namespace {
using namespace boost::ut;
using namespace derivative_tests;
using fluxion::Expr;
using fluxion::Mat;
using fluxion::Number;
using fluxion::Vec;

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

const suite<"derivative_constexpr_vectors"> derivative_vectors_suite = [] {
  tag("fn:fluxion::gradient") / "a gradient has the size of the variable"_test = [] {
    STATIC_EXPECT(has_gradient<Expr, Vec<3>, Vec<3>>);
    STATIC_EXPECT(has_gradient<int, Vec<3>, Vec<3>>);
    STATIC_EXPECT(!has_gradient<Expr, Expr, Expr>);
  };

  tag("fn:fluxion::jacobian") / "a Jacobian has a row for each component"_test = [] {
    STATIC_EXPECT(has_jacobian<Vec<2>, Vec<3>, Mat<2, 3>>);
    STATIC_EXPECT(!has_jacobian<Expr, Vec<3>, Mat<1, 3>>);
  };

  tag("fn:fluxion::hessian")
    / "a Hessian is a full matrix"_test = [] { STATIC_EXPECT(has_hessian<Expr, Vec<3>, Mat<3, 3>>); };
};
}// namespace

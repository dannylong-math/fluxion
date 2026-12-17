#ifndef FLUXION_DERIVATIVE_HPP
#define FLUXION_DERIVATIVE_HPP

/// @file
/// @brief Derivatives of expressions.

#include <fluxion/expr.hpp>

#include <cstdlib>
#include <utility>

namespace fluxion {

/// @brief Differentiates an expression by one variable, with all other variables held constant.
///
/// The result is an expression like any other: it can be used in a larger
/// formula and differentiated again. The work grows linearly with the number
/// of distinct subexpressions of `expression`.
///
/// @code
/// constexpr auto slope = function([](Expr x, Expr y) { return diff(x * x * y, x); });  // 2*x*y
/// const double result = slope(3.0, 5.0);  // 30.0
/// @endcode
///
/// @param expression The expression to differentiate. A number is accepted too; its derivative is 0.
/// @param variable The variable: a parameter of the lambda in which `diff` is called,
/// not changed before, as by `x += 1`.
/// Inside a function that is called with symbols it is still that function's
/// own parameter, so a derivative can be composed with any argument.
/// @return The derivative; 0 if `expression` does not depend on `variable`.
/// @throws expression_error if `variable` is not a variable, such as `2 * y` or
/// `Expr{ 2 }`, if it belongs to another function than `expression`, or if the
/// derivative contains a mistake, as listed for `Expr`.
template<expression_like Expression> [[nodiscard]] constexpr Expr diff(Expression expression, Expr variable)
{
  static_cast<void>(std::pair{ expression, variable });
  std::abort();// STUB(#10)
}

}// namespace fluxion

#endif

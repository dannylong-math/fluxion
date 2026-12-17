#ifndef FLUXION_DERIVATIVE_HPP
#define FLUXION_DERIVATIVE_HPP

/// @file
/// @brief Derivatives of expressions.

#include <fluxion/expr.hpp>
#include <fluxion/indexed.hpp>

#include <cstddef>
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
/// A component of a vector is a variable too: `diff(f, x(0))` and, for each value
/// of an index, `diff(f, x(i))`. For all components, `gradient` is shorter. The
/// derivative of a vector `v` is `vec<3>(i, diff(v(i), t))`.
///
/// @param expression The expression to differentiate. A number is accepted too; its derivative is 0.
/// @param variable The variable: a parameter of the lambda in which `diff` is called,
/// or a component of one, not changed before, as by `x += 1`.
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

/// @brief Differentiates an expression by each component of a vector.
///
/// Component i of the result is the derivative by `variable(i)`, with all other
/// components and all other variables held constant. The result can be used in a
/// larger formula and differentiated again.
///
/// All components together take a small multiple of the operations of
/// `expression`, however many components there are. That is much less than one
/// `diff` for each of them.
///
/// The result is written out, with a formula of its own for each component, only
/// if `expression` uses `unroll` for `variable`, see "Derivatives" at `unroll`.
///
/// @code
/// constexpr auto pull = function([](Vec<3> x) { return gradient(dot(x, x), x); });  // 2*x(i)
/// @endcode
///
/// @param expression The expression to differentiate. A number is accepted too; its gradient is 0.
/// @param variable The variables: a `Vec` that is a parameter of the lambda in which `gradient` is called.
/// @return The derivatives, as a vector of the same size.
/// @throws expression_error if `variable` is not a parameter, such as the
/// result of `vec`, if it belongs to another function than `expression`, or if a
/// derivative contains a mistake, as listed for `Expr`.
template<expression_like Expression, std::size_t Size>
[[nodiscard]] constexpr Vec<Size> gradient(Expression expression, Vec<Size> variable)
{
  static_cast<void>(std::pair{ expression, variable });
  std::abort();// STUB(#15)
}

/// @brief Differentiates each component of a vector by each component of another.
///
/// The entry in row i and column j is the derivative of `vector(i)` by
/// `variable(j)`.
///
/// If `unroll` wrote the vector out, the matrix is written out too, with a formula
/// of its own for each entry. An entry that is always 0, such as the derivative of
/// a production rate by a species that does not affect it, needs no operations and
/// adds no term to a sum over the matrix. A function that returns the matrix still
/// gives all entries. "Derivatives" at `unroll` has the full rule.
///
/// @code
/// constexpr auto slopes = function([](Vec<3> x, Index i) { return jacobian(vec<3>(i, x(i) * x(i)), x); });
/// // 2*x(i) on the diagonal, 0 elsewhere
/// @endcode
///
/// @param vector The vector to differentiate, of any size.
/// @param variable The variables: a `Vec` that is a parameter of the lambda in which `jacobian` is called.
/// @return The derivatives, with a row for each component of `vector` and a
/// column for each component of `variable`.
/// @throws expression_error for the same mistakes as `gradient`.
template<std::size_t Rows, std::size_t Columns>
[[nodiscard]] constexpr Mat<Rows, Columns> jacobian(Vec<Rows> vector, Vec<Columns> variable)
{
  static_cast<void>(std::pair{ vector, variable });
  std::abort();// STUB(#17)
}

/// @brief Differentiates an expression twice by the components of a vector.
///
/// The entry in row i and column j is the derivative by `variable(i)` and
/// `variable(j)`. It is the same as `jacobian(gradient(expression, variable), variable)`.
///
/// The result is a full matrix, with both halves. Fluxion uses the symmetry to
/// save work. If a function returns the Hessian, its numbers are exactly
/// symmetric, without any difference from rounding. It is written out in the same
/// cases as the gradient.
///
/// @code
/// constexpr auto curvature = function([](Vec<3> x) { return hessian(pow(sum(x), 2), x); });  // 2 everywhere
/// @endcode
///
/// @param expression The expression to differentiate. A number is accepted too; its Hessian is 0.
/// @param variable The variables: a `Vec` that is a parameter of the lambda in which `hessian` is called.
/// @return The second derivatives.
/// @throws expression_error for the same mistakes as `gradient`.
template<expression_like Expression, std::size_t Size>
[[nodiscard]] constexpr Mat<Size, Size> hessian(Expression expression, Vec<Size> variable)
{
  static_cast<void>(std::pair{ expression, variable });
  std::abort();// STUB(#17)
}

}// namespace fluxion

#endif

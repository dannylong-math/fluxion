#ifndef FLUXION_ALGEBRA_HPP
#define FLUXION_ALGEBRA_HPP

/// @file
/// @brief Algebra on request: changing the form of an expression, or protecting it.
///
/// Fluxion changes the form of a formula in three steps:
/// 1. **While it builds the formula**, always: every expression is kept in a
///    canonical form, in which like terms are collected and numbers are
///    computed, see "Simplification" at `Expr`. `x + x` is `2*x`, and `x / x` is 1.
/// 2. **On request**, with the functions of this file: `expand` multiplies out
///    products, `simplify` looks for rules that are too costly to look for in
///    every step, and `substitute` replaces a variable.
/// 3. **When a function is called with numbers**, after all derivatives are
///    taken: lowering chooses the form to compute, the cheapest one that is equal
///    in the algebra of real numbers, see `OperationCosts`.
///
/// The form that `expand`, `simplify` and `substitute` give is what derivatives,
/// further algebra and `to_string` see. It is not necessarily the form that is
/// computed, because lowering may change it again: `expand` does not make a
/// function slower, and does not make it faster either. To compute a part of a
/// formula in the form in which it was built, put it into a `barrier`.
///
/// All four take and give expressions of the function that is being built, and
/// follow the rules of `Expr`: they throw `expression_error` for a mistake, which is
/// a compile error when the expression is part of a `function`.

#include <fluxion/expr.hpp>

#include <cstdlib>

namespace fluxion {

/// @brief Multiplies out products of sums and powers of sums.
///
/// A product with a sum among its factors becomes a sum of products, and a power
/// of a sum with an exact positive integer as exponent becomes the product it
/// stands for, multiplied out. Like terms are then collected as always, which is
/// where cancellations come from:
/// - `(x + 1) * (x - 1)` is `x^2 - 1`
/// - `(x + 1) * (x + 1) - x * x` is `2*x + 1`
/// - `(x + 1) / y` is `x/y + 1/y`
///
/// It works on every part of the expression, also on the arguments of functions,
/// on the bases of other powers and on denominators: `exp((x + 1) * (x + 1))` is
/// `exp(x^2 + 2*x + 1)`, and `1 / ((x + 1) * (x + 1))` is `1 / (x^2 + 2*x + 1)`. A sum
/// in a denominator stays one factor, as does a sum under any power whose exponent is
/// not an exact positive integer, such as `sqrt(x + 1)`. Functions are not split:
/// `exp(x + y)` stays, and is not `exp(x) * exp(y)`. A `barrier` and what is inside it
/// stay as they are.
///
/// **Sums over an index.** The term of a sum is expanded, and the sum is split into
/// one sum for each of its terms. A factor that does not depend on the index moves
/// out of its sum, and a term without the index is multiplied by the number of values
/// that the index had, see "Range" at `Index`. With `m` the mean of a `Vec<3> x`:
/// `sum(i, (x(i) - m) * (x(i) - m))` is `sum(i, x(i)^2) - 2*m*sum(i, x(i)) + 3*m^2`.
/// A product or power of sums over an index is not multiplied out into a double
/// sum, because that would take N^2 operations instead of N: `sum(x) * sum(x)` stays
/// `sum(i, x(i))^2`.
///
/// **Size.** The result can be much larger than `expression`: a product of k sums
/// with m terms each has up to m^k terms, and a sum of m terms to the power n up to
/// (m + n - 1)! / (n! (m - 1)!). The compile time grows with the size of the result.
///
/// @code
/// constexpr auto difference = function([](Expr x) { return expand((x + 1) * (x - 1) - x * x); });
/// static_assert(to_string(difference) == "-1");
/// @endcode
///
/// @param expression The expression to expand. A number is accepted too, and returned as it is.
/// @return The expanded expression, which is equal to `expression` in the algebra of real numbers.
/// @throws expression_error if the result contains a mistake, as listed for `Expr`,
/// such as a constant with more than 64 parts.
template<expression_like Expression> [[nodiscard]] constexpr Expr expand([[maybe_unused]] Expression expression)
{
  std::abort();// STUB(#28)
}

/// @brief Looks for rules of algebra that Fluxion does not look for while it builds a formula.
///
/// They are left out of the canonical form because they are costly to look for in
/// every step. `simplify` tries each of them on every part of `expression`:
/// - `sin(x)^2 + cos(x)^2` is 1, and `cosh(x)^2 - sinh(x)^2` is 1. This holds also as
///   part of a larger sum and with factors, as far as the factors of the two terms
///   agree: `3*sin(x)^2 + 3*cos(x)^2 + y` is `3 + y`, and `2*sin(x)^2 + 3*cos(x)^2` is
///   `2 + cos(x)^2`.
/// - Multiplying out, as `expand` does, as in `(x + 1)^2 - x^2`, which is `2*x + 1`.
/// - Moving a common factor out of a sum: `a*x + a*y` is `a*(x + y)`.
///
/// It keeps a change only if the result has fewer parts, counted as for `Expr`:
/// numbers, operations and functions, where equal parts count once. So the result
/// never has more parts than `expression`, and simplifying it again changes
/// nothing. It never adds a function that `expression` does not have, so a number
/// type needs no more functions for the result, see `MathOverrides`.
///
/// **Sums over an index.** The term of a sum is simplified too. A sum whose term no
/// longer depends on its index becomes the term times the number of values that the
/// index had, see "Range" at `Index`: with a `Vec<3> x`,
/// `sum(i, sin(x(i))^2 + cos(x(i))^2)` is 3.
///
/// **What it does not do.**
/// - It does not factor polynomials: `(x^2 - 1) / (x - 1)` stays.
/// - Rules that hold only for some signs, such as `sqrt(x^2) = x`, apply only where
///   the sign is known, as they do while the formula is built.
/// - Equalities, such as `sum(x) == 1`, are not applied: they are applied only after
///   all derivatives are taken.
/// - A `barrier` and what is inside it stay as they are.
///
/// Lowering is not required to find these rules when a function is called, so call
/// `simplify` where a formula needs them.
///
/// The work grows at most with the square of the number of distinct parts of
/// `expression`. A multiplication that is tried is abandoned as soon as it is larger
/// than the part it came from.
///
/// @code
/// constexpr auto one = function([](Expr x) { return simplify(pow(sin(x), 2) + pow(cos(x), 2)); });
/// static_assert(to_string(one) == "1");
/// @endcode
///
/// @param expression The expression to simplify. A number is accepted too, and returned as it is.
/// @return The simplified expression, which is equal to `expression` in the algebra of real numbers.
/// @throws expression_error if the result contains a mistake, as listed for `Expr`.
template<expression_like Expression> [[nodiscard]] constexpr Expr simplify([[maybe_unused]] Expression expression)
{
  std::abort();// STUB(#28)
}

/// @brief Replaces a variable in an expression by another expression.
///
/// Every occurrence of `variable` in `expression` is replaced by `replacement`, in a
/// single pass: if `replacement` contains `variable`, as in `substitute(f, x, x + 1)`,
/// that occurrence stays. The result is built anew, in the canonical form, so
/// `substitute(x * y, y, 0)` is 0 and `substitute(x / 3, x, 1)` is the exact
/// fraction 1/3.
///
/// A typical use is the value of a formula at a reference point, such as an
/// enthalpy relative to that at 298.15 K: `h - substitute(h, temperature, 298.15)`. And
/// after a derivative, the slope at a point: `substitute(diff(f, x), x, 0)`.
///
/// To replace several variables at once, write the formula as a `function` and call
/// it with expressions: `f(y, x)` swaps the two arguments of `f`, which two
/// substitutions one after the other cannot do.
///
/// The variable is replaced inside a `barrier` too, and the barrier stays around the
/// result. A sum over an index is rebuilt with its term, so a sum whose term no longer
/// depends on its index becomes the term times the number of values that the index
/// had, as with `simplify`.
///
/// The work grows linearly with the number of distinct parts of `expression`, as
/// for `diff`, plus the work of building the result.
///
/// @code
/// constexpr auto slope_at_zero = function([](Expr x, Expr a) { return substitute(diff(exp(a * x), x), x, 0); });
/// static_assert(to_string(slope_at_zero) == "x1");
/// @endcode
///
/// @param expression The expression. A number is accepted too, and returned as it is.
/// @param variable The variable to replace: a parameter of the lambda, not changed
/// before, as by `x += 1`, or a component of one with a fixed subscript, as `x(0)`.
/// @param replacement What to put in its place: an expression of the same function,
/// or a number. It may not depend on an index that it is not summed over, as `y(i)`.
/// @return The expression with the variable replaced. It is `expression` if that does
/// not contain `variable`.
/// @throws expression_error if `variable` is not a variable, such as `2 * y`, or is a
/// component with an index, as `x(i)`; if `replacement` depends on an index; if
/// `variable` or `replacement` belongs to another function than `expression`; or if the
/// result contains a mistake, as listed for `Expr`, such as `substitute(1 / x, x, 0)`.
template<expression_like Expression, expression_like Replacement>
[[nodiscard]] constexpr Expr substitute([[maybe_unused]] Expression expression,
  [[maybe_unused]] Expr variable,
  [[maybe_unused]] Replacement replacement)
{
  std::abort();// STUB(#28)
}

/// @brief Keeps an expression in the form in which it was built, for a formula whose rounding matters.
///
/// Fluxion uses the algebra of real numbers: it may reorder, collect and cancel
/// terms, and share reciprocals, which changes the last digits of a result. Most
/// formulas do not care, but some are written for their rounding, such as the error
/// of a sum in compensated summation. Without a barrier, its formula below is 0.
///
/// **Outside the barrier**, `barrier(e)` is treated like a new variable whose value
/// is that of `e`. No rule of algebra looks into it: `barrier(a + b) - a` stays, while
/// `(a + b) - a` is `b`. Rules that treat it as a whole still apply:
/// `barrier(e) - barrier(e)` is 0, and `barrier(e) / barrier(e)` is 1.
///
/// **Inside the barrier**, Fluxion does not change `e`. That protects it from
/// - **simplification**: the canonical form of the formula around it, `expand`,
///   `simplify` and the rules that need a known sign
/// - **lowering**: `e` is computed in the form it has, without looking for a cheaper
///   one. Powers do not become `exp` and `log`, reciprocals are not shared, factors
///   are not moved out of sums, and no part of `e` is merged with a part outside.
/// - **floating-point reordering**: the operations of `e` are not regrouped, and none
///   is combined with operations outside.
///
/// Parts that are equal are still computed only once, inside a barrier as outside,
/// because that changes no result.
///
/// **What it does not protect.** C++ builds the argument before `barrier` is called,
/// so `e` is already in the canonical form: `barrier(a + b - a)` is `barrier(b)`, and
/// a sum of three or more terms, or a product of three or more factors, is added or
/// multiplied in the order of the canonical form, not in the order written. To fix
/// the order of every rounding, give each operation a barrier of its own:
/// `barrier(barrier(a + b) + c)`. An operation of two parts in a barrier of its own,
/// `+`, `-`, `*` or `/`, is computed as exactly that operation of the number type, and
/// rounds once, as in C++: `barrier(a / b)` is a division, not a multiplication by
/// `1 / b`. Inside a barrier, a power with an exact integer exponent n is computed by
/// multiplying from left to right, `x*x*x` for n = 3, and for a negative n as 1
/// divided by that product; every function, and any other power, is computed with the function of
/// the number type that `MathOverrides` selects.
///
/// **What it leaves to the compiler.** Fluxion computes each protected operation as
/// one operation of the number type, but how the program rounds is decided by the
/// compiler and its flags, which a barrier cannot change:
/// - `-ffast-math`, `-fassociative-math` and `-freciprocal-math` let the compiler
///   reorder and replace operations again.
/// - Contraction fuses a multiplication and an addition into one fused multiply-add,
///   which rounds once instead of twice. GCC and the compilers for GPUs do this by
///   default, and Clang can too. Compile with `-ffp-contract=off` to prevent it.
/// - The precision of the number type: on a processor that computes in more digits
///   than the type has, such as the x87 unit, intermediate results may keep them.
/// - The accuracy of `exp`, `log` and the other functions of the number type.
///
/// **Derivatives** pass through the barrier: the derivative of `barrier(e)` is that of
/// `e`, and it is not protected, so it is simplified like any formula. `substitute`
/// replaces a variable inside the barrier, and the barrier stays around the result.
///
/// A barrier can make a function slower, because lowering cannot improve what is
/// inside it. Put it around the parts whose rounding matters, not around a whole
/// formula.
///
/// @code
/// // The rounding error of a + b, exact if |a| >= |b|: Fast2Sum
/// constexpr auto rounding_error = function([](Expr a, Expr b) { return b - barrier(barrier(a + b) - a); });
/// const double result = rounding_error(1.0, 1.0e-20);  // 1.0e-20, where the formula without barriers is 0
/// @endcode
///
/// @param expression The expression to protect. A number is accepted too. A barrier
/// around a constant stays a formula, whose value is rounded to the number type of the
/// call before it is used: `barrier(Expr{ 1 } / 3) * 3` is not the exact 1.
/// @return The protected expression, equal to `expression` in value.
template<expression_like Expression> [[nodiscard]] constexpr Expr barrier([[maybe_unused]] Expression expression)
{
  std::abort();// STUB(#28)
}

}// namespace fluxion

#endif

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
///    taken: lowering chooses the form to compute. It may replace a part by a
///    cheaper one that is equal in the algebra of real numbers, where it finds one,
///    see `OperationCosts`.
///
/// The form that `expand`, `simplify` and `substitute` give is what derivatives,
/// further algebra and `to_string` see, and it is where lowering starts. Lowering
/// is not required to find the rules that `simplify` looks for, and Fluxion does not
/// factor polynomials, so it is not guaranteed to undo a change. In particular,
/// `expand` can make the computed formula larger and slower: `pow(x + 1, 20)` takes
/// about 5 multiplications, and its expanded form has 21 terms, which nothing turns
/// back into the power. Where terms cancel, as in `(x + 1) * (x - 1) - x * x`, it can
/// make it smaller and faster instead. It can also change how the result rounds. To
/// compute a part of a formula in the form in which it was built, put it into a
/// `barrier`.
///
/// **Sums that differ only in their index.** In the canonical form, two sums or
/// products over an index are equal parts if they differ only in the name of their
/// index and have the same range: `sum(x)`, `sum(i, x(i))` and `sum(j, x(j))` are one
/// part, so `sum(i, x(i)) - sum(j, x(j))` is 0, and like terms with such sums are
/// collected as with any other part. This holds in every step, also while a formula
/// is built, so it does not depend on the name an index has in the lambda.
///
/// All four take and give expressions of the function that is being built, and
/// follow the rules of `Expr`: they throw `expression_error` for a mistake, as each
/// of them lists, which is a compile error when the expression is part of a
/// `function`.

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
/// `exp(x^2 + 2*x + 1)`. A sum in a denominator stays one factor: a power of a sum
/// with an exact negative integer -n as exponent, `b^-n`, becomes `expand(b^n)^-1`, so
/// `1 / ((x + 1) * (x + 1))`, which is `(x + 1)^-2`, becomes `1 / (x^2 + 2*x + 1)`. A sum
/// under any other power whose exponent is not an exact positive integer stays one
/// factor too, with its terms expanded, as in `sqrt(x + 1)`. Functions are not split:
/// `exp(x + y)` stays, and is not `exp(x) * exp(y)`. A `barrier` and what is inside it
/// stay as they are.
///
/// **Sums over an index.** The term of a sum is expanded, and the sum is split into
/// one sum for each of its terms. A factor that does not depend on the index moves
/// out of its sum, and a term without the index is multiplied by the number of values
/// that the index had, see "Range" at `Index`. A sum inside a factor does not make the
/// factor depend on the index that it sums over itself. With a `Vec<3> x` and `m`
/// another parameter of the lambda, `sum(i, (x(i) - m) * (x(i) - m))` is
/// `sum(i, x(i)^2) - 2*m*sum(i, x(i)) + 3*m^2`. If `m` is the mean, `sum(x) / 3`, the
/// terms are collected further, to `sum(i, x(i)^2) - 1/3*sum(i, x(i))^2`, because
/// sums that differ only in their index are equal parts, see the description of
/// this file. A `barrier` is a factor like any other here: it moves out of a sum if it
/// does not contain the sum's index, and stays in the term if it does.
///
/// The sums that come from a split keep the range of the index of the sum they came
/// from, which is not found again from their own terms, and they are not checked for
/// sizes again, so splitting never changes the value and never throws. Where the
/// range that a split sum's own term would give is longer, the sum has the condition
/// as a factor of its term, printed by `to_string` in square brackets as for
/// derivatives: `[i > a]` if the first value is a + 1, and `[i < b]` if the last
/// value is b - 1, as in `x(i)*[i > 0]*[i < 2]`. With a `Vec<3> x`,
/// `sum(i, x(i + 1) - x(i))`, in which `i` runs over 0 and 1, is
/// `sum(i, x(i + 1)) - sum(i, x(i)*[i < 2])`, which is `x(2) - x(0)` as before. With a
/// `Vec<2> h` too, the staggered sum `sum(i, h(i) * (x(i + 1) - x(i)))` is
/// `sum(i, h(i)*x(i + 1)) - sum(i, h(i)*x(i))`: the second sum has the range 0 and 1
/// of the sum it came from, which its own term gives as well, so it needs no
/// condition, and it is not the size mistake that `sum(i, h(i) * x(i))` written by
/// hand would be.
///
/// A product or power of sums over an index is not multiplied out into a double
/// sum, because that would take N^2 operations instead of N: `sum(x) * sum(x)` stays
/// `sum(i, x(i))^2`. A product over an index is not multiplied out either, because a
/// product of N sums of two terms has 2^N terms: `prod(i, x(i) + 1)` stays as it is,
/// and only its factor is expanded.
///
/// **Size.** The result can be much larger than `expression`: a product of k sums
/// with m terms each has up to m^k terms, and a sum of m terms to the power n up to
/// (m + n - 1)! / (n! (m - 1)!). The compile time grows with the size of the result,
/// and so can the time to compute it, see the description of this file.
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
/// 1. `sin(x)^2 + cos(x)^2` is 1, and `cosh(x)^2 - sinh(x)^2` is 1. This holds also as
///    part of a larger sum and with factors, as far as the factors of the two terms
///    agree: `3*sin(x)^2 + 3*cos(x)^2 + y` is `3 + y`, and `2*sin(x)^2 + 3*cos(x)^2` is
///    `2 + cos(x)^2`.
/// 2. Multiplying out, as `expand` does, as in `(x + 1)^2 - x^2`, which is `2*x + 1`.
/// 3. Moving the factors that all terms of a sum have in common out of it, each with
///    the lowest power it has in them: `a*x + a*y` is `a*(x + y)`, and `a^2*x + a*y` is
///    `a*(a*x + y)`. A factor that only some of the terms have stays, as in
///    `a*x + a*y + 1`, and numbers do not move out: `2*x + 4*y` stays.
///
/// It keeps a change only if the result has fewer parts, counted as for `Expr`:
/// numbers, operations and functions, where equal parts count once. So the result
/// never has more parts than `expression`.
///
/// **Order.** Two changes that each make an expression smaller can exclude each
/// other, so the order in which they are tried is fixed, and with it the result. One
/// pass goes over the parts of the expression from the innermost outward, and tries
/// the rules on each part in the order of the list above, each once. Within a part,
/// terms and factors are taken in the order of the canonical form. One change can
/// make another one possible: in `(sin(z) + 1)^2 + cos(z)^2 - 2*sin(z)`, rule 1 finds
/// nothing, and multiplying out gives the smaller `sin(z)^2 + cos(z)^2 + 1`. In the
/// next pass, rule 1 makes it 2. So `simplify` goes over the whole expression again
/// as long as the last pass changed something, and stops after a pass that changed
/// nothing. Simplifying the result again therefore changes nothing.
///
/// **Multiplying out** is tried on a whole sum at once, or on a product or power that
/// is not a term of a sum. Its products and powers of sums are multiplied out one
/// after the other in the order of the canonical form, and like terms are collected
/// with the other terms as they come. The attempt is abandoned as soon as the sum
/// being built has more parts than the part it came from, or once it has formed as
/// many products as the square of that number, and the change is kept only if it
/// ends with fewer parts. So `(x + 1)^2 - x^2` becomes `2*x + 1`, but
/// `(x + 1)^10 * (x - 1)^10 - (x^2 - 1)^10`, which is 0, stays: either of its terms,
/// multiplied out, is larger than the whole. Call `expand` for such a formula.
///
/// It never adds a function that `expression` does not have, so a number type needs
/// no more functions for the result, see `MathOverrides`.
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
/// One pass takes work that grows at most with the cube of the number of distinct
/// parts of `expression`, because multiplying out a sum forms at most as many
/// products as the square of its number of parts. Every pass but the last removes
/// at least one part, so there are at most as many passes as parts, and the work
/// grows at most with the fourth power of the number of parts. Most expressions need two or three passes.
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
/// **Inside a `barrier`** the variable is replaced too, but nothing else changes: each
/// occurrence becomes `replacement`, in its own canonical form, and the formula
/// around it in the barrier is not simplified or rebuilt, so
/// `substitute(barrier(a + b), b, 2 * a)` is `barrier(a + 2*a)`, computed as `a` plus
/// `2*a`, not as `3*a`. Numbers do not fold there either: if every variable in a
/// barrier is replaced by a number, it stays a formula, whose value is rounded to the
/// number type of the call, as for a barrier around a constant.
///
/// The mistakes looked for inside a barrier are those that need no folding, of an
/// operation applied directly to a replacement that is a number:
/// - a division by the number 0, or a negative integer power of it, as in
///   `substitute(barrier(a / b), b, 0)`
/// - a function or power of a number outside its real domain, as in
///   `substitute(barrier(sqrt(b)), b, -1)`
///
/// A barrier without variables is a constant, so the limit of 64 parts of `Expr`
/// holds for it, and for a constant that it is part of. Its parts are counted as they
/// stand, without folding, and the barrier itself is not a part. Anything that would
/// show only after the formula of numbers is computed is left to run time, because a
/// barrier is computed in the number type of the call, which decides its value: a
/// divisor such as `b - 1`, or an argument such as `sqrt(b - 2)`, for b = 1, gives
/// infinity or NaN there, as for a constant that stays a formula, see `Expr`.
///
/// Outside the barrier, it is a whole again, as `barrier` describes: two barriers that
/// became equal are equal parts, so their difference is 0.
///
/// **Sums over an index.** A sum over an index is rebuilt with its term, so a sum whose
/// term no longer depends on its index becomes the term times the number of values
/// that the index had, as with `simplify`. A component with a fixed subscript also
/// appears in a sum through the index: in `sum(i, x(i))`, `x(i)` is `x(0)` for i = 0.
/// There it is replaced for that value of the index only, and stays for all others,
/// in the same way as `diff(f, x(0))` treats it: with a condition, see `to_string`.
/// So `substitute(sum(x), x(0), 0)` is `sum(i, x(i)*[i > 0])`, which is 5 for the
/// components 1, 2 and 3. For a component in the middle, such as `x(1)`, the terms
/// with i < 1 and i > 1 keep `x(i)`, and the term with i = 1 has `replacement`. The
/// same holds for a shifted subscript, such as `x(i + 1)`, for which the condition is
/// on the value of `i` that selects the variable, and in a product or a `vec`. This is
/// not a mistake, because sums over the components are how a formula of a mixture is
/// written, and setting one component to a value is a common use.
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
/// component with an index, as `x(i)`; if `replacement` depends on an index that it is
/// not summed over; if `variable` or `replacement` belongs to another function than
/// `expression`; or if the result contains a mistake, as listed for `Expr`, such as
/// `substitute(1 / x, x, 0)`. Inside a `barrier`, only the mistakes listed under
/// "Inside a `barrier`" are looked for.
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
///   are not moved out of sums, and no operation of `e` is combined with one outside
///   into a different operation.
/// - **floating-point reordering**: the operations of `e` are not regrouped, and none
///   is combined with operations outside.
///
/// Sharing is not combining: a part that is equal to another, the same operation of
/// the same operands, is still computed only once, inside a barrier, across its
/// boundary and outside, because that changes no result. So if `a + b` is also used
/// outside `barrier(a + b)`, it is computed once for both.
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
/// divided by that product. A product with factors of negative integer power is one
/// division: the product of the other factors divided by the product of these with
/// positive powers, each in the order of the canonical form. So `barrier(a / (b * b))`,
/// which is `a * b^-2` in canonical form, is `a / (b*b)`, not `a * (1 / (b*b))`. Every
/// function, and any other power, is computed with the function of the number type
/// that `MathOverrides` selects.
///
/// **Sums over an index.** A sum, or a product, over an index inside a barrier is
/// computed in the order of its index, from its first value to its last, one term after
/// the other, and is not split into lanes or regrouped; this can make it slower than
/// the same sum outside a barrier. A barrier may also contain an index that is not
/// summed inside it, as in `sum(i, barrier(x(i) * y(i)))`: then each term is protected
/// on its own, and the sum around it is not, so it may be reordered and split into
/// lanes. The subscripts inside a barrier count for the range and the sizes of the
/// index as any other, see "Range" at `Index`. Within a sum, a barrier is a factor
/// like a variable: `expand` and `simplify` move it out of the sum if it does not
/// contain the sum's index, and leave it in the term if it does.
///
/// **What it leaves to the compiler.** Fluxion computes each protected operation as
/// one operation of the number type, but how the program rounds is decided by the
/// compiler and its flags, which a barrier cannot change:
/// - `-ffast-math`, `-fassociative-math` and `-freciprocal-math` let the compiler
///   reorder and replace operations again.
/// - Contraction fuses a multiplication and an addition into one fused multiply-add,
///   which rounds once instead of twice. GCC and the compilers for GPUs do this by
///   default, also across statements. Clang's default, `-ffp-contract=on`, fuses them
///   within one C++ expression, and Fluxion may compute several protected operations
///   in one C++ expression. Compile with `-ffp-contract=off` to prevent it.
/// - The precision of the number type: on a processor that computes in more digits
///   than the type has, such as the x87 unit, intermediate results may keep them.
/// - The accuracy of `exp`, `log` and the other functions of the number type.
///
/// **Derivatives** pass through the barrier: the derivative of `barrier(e)` is that of
/// `e`, and it is not protected, so it is simplified like any formula. `substitute`
/// replaces a variable inside the barrier, changes nothing else there, and the barrier
/// stays around the result, see "Inside a `barrier`" at `substitute`.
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
/// @throws expression_error if `expression` is a number that is a mistake as listed for
/// `Expr`: infinite, not a number, or one whose exact value overflows. The barrier
/// itself is not a part, so it does not count for the limit of 64 parts of a
/// constant, and an `Expr` that is valid gives a valid barrier.
template<expression_like Expression> [[nodiscard]] constexpr Expr barrier([[maybe_unused]] Expression expression)
{
  std::abort();// STUB(#28)
}

}// namespace fluxion

#endif

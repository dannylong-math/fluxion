#ifndef FLUXION_DOMAIN_HPP
#define FLUXION_DOMAIN_HPP

/// @file
/// @brief Comparisons of expressions, and facts about the variables of a function.
///
/// A comparison such as `T > 0` gives a `Condition`. It has two uses:
/// - `select(condition, a, b)` in `functions.hpp` chooses between two formulas,
///   as `min`, `max` and `abs` do.
/// - `assume(condition)` states a fact about the variables, such as that a
///   temperature is positive. `assume(simplex(x))` states that `x` holds mole fractions.
///
/// **What facts are for.** Some rules of algebra hold only for some signs:
/// `sqrt(T^2)` is `T` only where `T` is not negative, and `log(T^n)` is `n*log(T)` only
/// where `T` is positive. Fluxion applies such a rule only where it knows the sign,
/// and only if it keeps the derivatives too, see `assume`. It works the sign of an expression out from
/// - the facts, each about the difference of the two sides of its comparison:
///   `assume(T > Tc)` says that `T - Tc` is positive
/// - the numbers in the expression, and the entries of the tables: a `Table` whose
///   entries are all positive needs no fact
/// - the functions and operations: a product or quotient of positive factors is
///   positive, a sum of terms that are not negative is not negative, and so are
///   `exp`, `sqrt`, `abs`, squares and other even powers
///
/// Facts about signs are used at any time, also before derivatives are taken.
/// Equalities, such as `sum(x) == 1`, are applied only after all derivatives are
/// taken, because replacing `sum(x)` by 1 would change the derivatives by `x(i)`.
/// So only the function that is called with numbers applies them, after its own
/// derivatives. A function that is inserted into another is inserted as written,
/// with none of its equalities applied: they become facts of the function that
/// calls it, see `assume`. If they were applied first, an inserted Gibbs energy
/// with the term `sum(x) * R * T * log(p / p0)` would lose `R T log(p / p0)` from
/// its gradient, and so from every chemical potential.
///
/// The rules that need a sign say so where they are documented, as in
/// `functions.hpp`. So far Fluxion tracks only signs: `assume(T > 200)` says that
/// `T - 200` is positive, but not yet that `T` is. State `assume(T > 0)` too.
///
/// **Outside the stated domain, the result of a call is unspecified.** The domain
/// is the set of arguments for which every fact holds where it applies, see
/// `assume`; inside it, `assume` says what a fact may change. Neither the
/// call nor the formula checks the arguments, because that would cost time on
/// every call. The result may be NaN, infinite, or a finite number that differs from
/// the formula as written: with `assume(T > 0)`, `sqrt(T * T)` is `T`, so it gives -2
/// for T = -2. It may differ between compilers, options and versions of Fluxion.
/// The call still only computes: it does not throw, crash or have undefined
/// behavior. `Function::in_domain` checks arguments, for tests and debug builds.

#include <fluxion/expr.hpp>
#include <fluxion/indexed.hpp>

#include <cstddef>
#include <cstdlib>

namespace fluxion {

/// @brief The result of comparing two expressions, as in `T > 0`, for `select` and `assume`.
///
/// A condition is a formula, like an `Expr`: it is true or false only once the
/// function is called with numbers. So it **cannot be used as a `bool`**:
/// `if (T > 0)`, `!(T > 0)`, `T > 0 && p > 0` and `(T > 0) ? a : b` do not compile, and
/// neither do `std::max(x, y)` and `std::sort` on expressions, which compare them.
/// Use `select` or an unqualified `max` instead, which also works after
/// `using std::max;`, and one `assume` for each fact.
///
/// This holds also for a condition without variables, such as `Expr{ 1 } < 2`, so
/// that its type does not depend on the values in it.
///
/// **Components.** A condition with an `Index`, as in `x(i) > 0`, is one condition for
/// each value of the index, with its range from the subscripts as in a sum, see
/// `Index`. In `select`, the index is that of the sum or the `vec` around it:
/// `sum(i, select(x(i) > 0, x(i), 0))` adds the positive components. In `assume`, the
/// fact holds for every value: `assume(x(i) >= 0)` for all components. A vector
/// cannot be compared as a whole.
///
/// **At run time**, a comparison with NaN is false, as in C++. So `select` gives its
/// second value where the condition involves a NaN, except for `!=`, which is true.
/// Fluxion may write a comparison in an equivalent form, such as `Tc < T` for
/// `T > Tc`, but never negates it, so this rule holds also after simplification.
///
/// A condition follows the rules of `Expr` for its lifetime and size: it is valid
/// only while the lambda that received its variables runs, and it is trivially
/// copyable. Only a comparison makes one.
///
/// @code
/// constexpr auto positive_part = function([](Expr x) { return select(x > 0, x, 0); });
/// const double result = positive_part(-2.0);  // 0.0
/// @endcode
class Condition
{
public:
  /// @brief Only a comparison makes a condition.
  Condition() = delete;

  /// @brief Rejects the use as a `bool`, as in `if (x > 0)`: write `select(x > 0, a, b)`.
  explicit operator bool() const = delete;
};

/// @brief Compares two expressions: whether the first is less than the second.
///
/// @code
/// constexpr auto lower = function([](Expr x, Expr y) { return select(x < y, x, y); });
/// const double result = lower(1.0, 2.0);  // 1.0
/// @endcode
///
/// @param lhs The first expression; a number if `rhs` is an expression.
/// @param rhs The second expression; a number if `lhs` is an expression.
/// @return The condition, which cannot be used as a `bool`.
/// @throws expression_error if the expressions belong to different functions.
template<class Lhs, class Rhs>
  requires detail::symbolic_arguments<Lhs, Rhs>
[[nodiscard]] constexpr Condition operator<([[maybe_unused]] Lhs lhs, [[maybe_unused]] Rhs rhs)
{
  std::abort();// STUB(#22)
}

/// @brief Compares two expressions: whether the first is less than or equal to the second.
///
/// @code
/// constexpr auto capped = function([](Expr x) { return select(x <= 1, x, 1); });
/// const double result = capped(3.0);  // 1.0
/// @endcode
///
/// @param lhs The first expression; a number if `rhs` is an expression.
/// @param rhs The second expression; a number if `lhs` is an expression.
/// @return The condition, which cannot be used as a `bool`.
/// @throws expression_error if the expressions belong to different functions.
template<class Lhs, class Rhs>
  requires detail::symbolic_arguments<Lhs, Rhs>
[[nodiscard]] constexpr Condition operator<=([[maybe_unused]] Lhs lhs, [[maybe_unused]] Rhs rhs)
{
  std::abort();// STUB(#22)
}

/// @brief Compares two expressions: whether the first is greater than the second.
///
/// @code
/// constexpr auto step = function([](Expr x) { return select(x > 0, 1, 0); });
/// const double result = step(2.0);  // 1.0
/// @endcode
///
/// @param lhs The first expression; a number if `rhs` is an expression.
/// @param rhs The second expression; a number if `lhs` is an expression.
/// @return The condition, which cannot be used as a `bool`.
/// @throws expression_error if the expressions belong to different functions.
template<class Lhs, class Rhs>
  requires detail::symbolic_arguments<Lhs, Rhs>
[[nodiscard]] constexpr Condition operator>([[maybe_unused]] Lhs lhs, [[maybe_unused]] Rhs rhs)
{
  std::abort();// STUB(#22)
}

/// @brief Compares two expressions: whether the first is greater than or equal to the second.
///
/// @code
/// constexpr auto ramp = function([](Expr x) { return select(x >= 0, x, 0); });
/// const double result = ramp(2.0);  // 2.0
/// @endcode
///
/// @param lhs The first expression; a number if `rhs` is an expression.
/// @param rhs The second expression; a number if `lhs` is an expression.
/// @return The condition, which cannot be used as a `bool`.
/// @throws expression_error if the expressions belong to different functions.
template<class Lhs, class Rhs>
  requires detail::symbolic_arguments<Lhs, Rhs>
[[nodiscard]] constexpr Condition operator>=([[maybe_unused]] Lhs lhs, [[maybe_unused]] Rhs rhs)
{
  std::abort();// STUB(#22)
}

/// @brief Compares two expressions: whether they are equal.
///
/// This compares values at run time, not formulas: there is no `bool` that says
/// whether two expressions are the same. Compare `to_string` of both for that.
///
/// @code
/// constexpr auto sinc = function([](Expr x) { return select(x == 0, 1, sin(x) / x); });
/// const double result = sinc(0.0);  // 1.0
/// @endcode
///
/// @param lhs The first expression; a number if `rhs` is an expression.
/// @param rhs The second expression; a number if `lhs` is an expression.
/// @return The condition, which cannot be used as a `bool`.
/// @throws expression_error if the expressions belong to different functions.
template<class Lhs, class Rhs>
  requires detail::symbolic_arguments<Lhs, Rhs>
[[nodiscard]] constexpr Condition operator==([[maybe_unused]] Lhs lhs, [[maybe_unused]] Rhs rhs)
{
  std::abort();// STUB(#22)
}

/// @brief Compares two expressions: whether they differ.
///
/// @code
/// constexpr auto ratio = function([](Expr x, Expr y) { return select(y != 0, x / y, 0); });
/// const double result = ratio(1.0, 0.0);  // 0.0
/// @endcode
///
/// @param lhs The first expression; a number if `rhs` is an expression.
/// @param rhs The second expression; a number if `lhs` is an expression.
/// @return The condition, which cannot be used as a `bool`.
/// @throws expression_error if the expressions belong to different functions.
template<class Lhs, class Rhs>
  requires detail::symbolic_arguments<Lhs, Rhs>
[[nodiscard]] constexpr Condition operator!=([[maybe_unused]] Lhs lhs, [[maybe_unused]] Rhs rhs)
{
  std::abort();// STUB(#22)
}

/// @brief Several facts that are stated together, such as those of `simplex`.
///
/// It is for `assume` only, and cannot be used in `select`. It follows the rules
/// of `Condition` for its lifetime.
///
/// @code
/// constexpr auto mixing = function([](Vec<3> x, Index i) {
///   assume(simplex(x));
///   return sum(i, xlogx(x(i)));
/// });
/// @endcode
class Domain
{
public:
  /// @brief Only `simplex` makes a domain.
  Domain() = delete;
};

/// @brief States that a vector holds fractions: no component is negative, and they add up to 1.
///
/// This is `x(i) >= 0` for every component together with `sum(x) == 1`. The
/// inequalities are used like any other fact. The equality is applied only after
/// all derivatives are taken, also those of a function that this one is inserted
/// into, so `gradient` treats the components as independent variables, as chemical
/// potentials do. For derivatives along the simplex, write the last fraction as 1
/// minus the others yourself.
///
/// For numbers, the sum may be off by rounding, within the tolerance that `assume`
/// defines, here the square root of the machine epsilon times 1 plus the sum of
/// the absolute values of the fractions: about 3e-8 in `double`.
///
/// @code
/// constexpr auto mixing = function([](Vec<3> x, Index i) {
///   assume(simplex(x));
///   return sum(i, xlogx(x(i)));
/// });
/// @endcode
///
/// @param x The vector, of any size.
/// @return The facts, for `assume`.
template<std::size_t Size> [[nodiscard]] constexpr Domain simplex([[maybe_unused]] Vec<Size> x)
{
  std::abort();// STUB(#22)
}

/// @brief States a fact about the variables of the function that is being built.
///
/// Call it in the lambda given to `function()`, or in a plain C++ function that the
/// lambda calls. The fact holds for the whole formula, wherever in the lambda it is
/// stated, and so for every expression made from its variables. State facts first:
/// that is easier to read, and lets Fluxion simplify while it builds the formula.
///
/// A fact stated in a plain C++ function cannot be told apart from one that the
/// lambda states itself: it is the lambda's own, and applies everywhere, also
/// inside a `select`. Only the facts of a `Function` that is inserted are limited
/// to where its value is used, see "Composition" below. So a helper that states
/// facts and is used in a value of `select` must be made with `function()`: as a
/// plain C++ function, its facts would contradict those of the other value, or
/// decide the condition of the `select`.
///
/// **What it does.** The fact allows rules that hold only for some signs, as the
/// description of this file explains, and removes a `select` whose condition it
/// decides, and a `min`, `max` or `abs` whose two values it orders strictly. Inside
/// the domain, a fact that is an inequality never changes the result, or any of its
/// derivatives, by more than rounding. That includes the edge of the domain, where a
/// fact such as `x >= 0` holds with equality: there it allows only rules that keep
/// the derivatives. So `x > 0` removes `abs(x)` and `max(x, 0)`, but `x >= 0` does
/// not: at x = 0 their derivatives are the means of both sides, 0 and 0.5, and
/// would become 1. `x >= 0` does remove `select(x >= 0, a, b)`, whose derivative at
/// x = 0 is already that of `a`. A call does not check facts; `Function::in_domain` does.
///
/// **Equalities** are applied as if they held exactly, and only after all
/// derivatives are taken, see the description of this file.
///
/// For numbers, an equality holds within a tolerance, because the last digits of
/// its sides depend on rounding. It holds if every term of its two sides is finite
/// and the difference of the sides is no larger than the square root of the machine
/// epsilon times the sum of the absolute values of those terms. The terms are the
/// summands of each side as written: a sum over an index, as in `sum(x)` or `dot`,
/// gives one for each of its summands, and anything else, such as a product, is one
/// term. So the tolerance stays the same when a term moves to the other side, and
/// `x(0) - x(1) == 0` accepts the same numbers as `x(0) == x(1)`. It is 0 only where
/// every term is 0: a single term compared with 0, as in `x == 0`, has no scale, and
/// holds only for 0. Writing a term as a sum, as `2 * a - 2 * b` for `2 * (a - b)`,
/// can only make the tolerance larger. An equality with an infinite or NaN term
/// does not hold, not even `inf == inf`. The epsilon is that of the type that
/// `Function::in_domain` computes in, and that of `double` for a fact that is
/// checked while compiling, see "Composition" below.
///
/// Where the two sides of an equality differ, by rounding or by up to this
/// tolerance, the result can change by as much as that difference does in the
/// formula: with `assume(simplex(x))`, a term `c * sum(x)` becomes `c`, so
/// fractions that add up to 1 + 1e-8 change it by about 1e-8 * c. Divide the
/// fractions by their sum before the call where that matters.
///
/// **Composition.** The facts of a function carry over when it is inserted into
/// another, as facts about the arguments: if `f` assumes `T > 0`, then `f(2 * t)`
/// assumes `2 * t > 0` in the function that calls it. They apply where the value of
/// the call reaches the result. If it is used only in the values of `select`, they
/// apply only where one of those values is chosen, at every level of nesting, and
/// simplify only that value and its derivatives. So the condition of
/// `select(t > 0, f(t), 0)` stays, and the result for t = -1 is 0, inside the
/// domain. Two values of a `select` may even assume facts that contradict each
/// other, such as two forms of a formula for each side of a temperature. `min`,
/// `max` and `abs` use both of their values, to compare them, so the facts of both
/// apply. The facts that the lambda itself states, also in a plain C++ function
/// that it calls, apply everywhere, also in a `select`.
///
/// The equalities of an inserted function are carried over in the same way, and
/// are never applied to the formula that is inserted: the function that is called
/// with numbers applies them, after its own derivatives. So `gradient(f(t, y), y)`
/// is the gradient of the formula of `f` as written, and if `f` assumes
/// `simplex(x)`, then `sum(y) == 1` is applied to the gradient afterwards.
///
/// A fact that becomes a statement about numbers, as with a `Table` for a `Vec`,
/// is checked while compiling, with the tolerance above for an equality. So
/// `simplex(x)` checks that the entries of a table that takes the place of `x` are
/// not negative and add up to 1.
///
/// @code
/// constexpr auto distance = function([](Expr x) {
///   assume(x > 0);
///   return sqrt(x * x);  // x
/// });
/// const double result = distance(3.0);  // 3.0
/// @endcode
///
/// @param fact The fact, a comparison of expressions of the function.
/// @throws expression_error if the fact contradicts its numbers, as `assume(Expr{ -1 } > 0)`
/// does, or another fact that applies at the same place, as `assume(T < 0)` after
/// `assume(T > 0)`. Fluxion reports the contradictions that it finds while it works
/// out signs, which need not be all.
/// Also for the mistakes listed for `Expr` and `Index`.
constexpr void assume([[maybe_unused]] Condition fact)
{
  std::abort();// STUB(#22)
}

/// @brief States several facts about the variables of the function that is being built, such as `simplex(x)`.
///
/// Each of them is stated as with a single `Condition`.
///
/// @code
/// constexpr auto mixing = function([](Vec<3> x, Index i) {
///   assume(simplex(x));
///   return sum(i, xlogx(x(i)));
/// });
/// @endcode
///
/// @param facts The facts.
/// @throws expression_error for the same reasons as with a single `Condition`.
constexpr void assume([[maybe_unused]] const Domain &facts)
{
  std::abort();// STUB(#22)
}

}// namespace fluxion

#endif

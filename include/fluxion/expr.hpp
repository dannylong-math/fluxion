#ifndef FLUXION_EXPR_HPP
#define FLUXION_EXPR_HPP

/// @file
/// @brief Symbolic expressions and their arithmetic.

#include <fluxion/number.hpp>

#include <concepts>
#include <cstdlib>

namespace fluxion {

class Expr;

/// @brief What an expression can be built from: an `Expr`, or a number that a `Number` can be made from.
template<class T>
concept expression_like = std::same_as<T, Expr> || std::same_as<T, Number> || integer_number<T> || double_number<T>;

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief Expressions and numbers, at least one of them an expression.
  template<class... Args>
  concept symbolic_arguments = (std::same_as<Args, Expr> || ...) && (expression_like<Args> && ...);

}// namespace detail

/// @brief A symbolic expression of real variables.
///
/// The parameters of a lambda given to `function()` are its variables. All
/// other expressions are made from them and from numbers, with `+ - * /`,
/// `+= -= *= /=`, the math functions in `functions.hpp` and derivatives. The
/// components of a `Vec` and the sums in `indexed.hpp` are expressions too.
///
/// Numbers can be used directly, as in `2 * x` and `1 - x`. Only a constant on
/// its own has to be written out, as in `Expr sum{ 0 }`. Integers and fractions
/// stay exact: write `x / 3` or `Expr{ 1 } / 3`, because C++ computes `1 / 3` as
/// the integer 0 before Fluxion sees it.
///
/// **Assignment.** `x += y` means `x = x + y`, and `-=`, `*=` and `/=` work alike.
/// They change only this one `Expr`, not the expressions that were made from it
/// before. After `x += 1`, a parameter `x` of a lambda is no longer a variable but
/// the sum of the variable and 1, so `diff(f, x)` is then a mistake. To keep the
/// variable, change a copy, as in `Expr shifted = x; shifted += 1;`.
///
/// **Simplification.** Expressions follow the algebra of real numbers, not of
/// floating-point numbers: terms may be reordered, collected and cancelled.
/// So `x / x` is 1, even where x is 0 at run time, and the last digits of a
/// result can differ from those of the formula as written.
///
/// **Constants** are expressions without variables. Arithmetic on numbers gives
/// a number at once, so `Expr{ 1 } / 3` is the fraction 1/3. A power with an exact
/// integer as exponent is arithmetic too, also for a `double` base:
/// `pow(Expr{ 10.0 }, 3)` is the number 1000.0, and `pow(Expr{ 10.0 }, 400)` is a
/// mistake, because it is infinite. With any other exponent, `pow` of numbers
/// stays a formula.
///
/// Any other math function of a number stays a formula, unless its result is
/// exact, as for `exp(Expr{ 0 })`. So `exp(Expr{ 2 })` is computed in the number
/// type of the call, and a `long double` gets all its digits. Such a formula may
/// have up to 64 parts after simplification: numbers, operations and functions,
/// where equal parts count once. `exp(sqrt(Expr{ 2 }))` has 3. An expression with
/// variables has no limit.
///
/// **Mistakes** throw `expression_error`, which is a compile error when the
/// expression is part of a `function`:
/// - dividing by an expression that is the constant 0, also after
///   simplification, as in `1 / (x - x)`
/// - a math function of a number outside its real domain, as in `sqrt(Expr{ -1 })`
/// - a number, written or computed, that is infinite or not a number, or
///   whose exact value overflows (see `Number`)
/// - a constant with more than 64 parts
/// - combining variables that belong to different functions
/// - wrong use of an index, as listed for `Index`
///
/// Values at run time never throw: there, `1 / x` with x = 0 is infinite. The
/// same holds for a constant that stays a formula, because it has no value
/// before the call: `exp(Expr{ 1000 })` is infinite in `double`, and
/// `log(1 - exp(Expr{ 2 }))` is NaN. The entries that an `Index` selects from a
/// `Table` count as values at run time too, unless `unroll` writes them out.
///
/// **Lifetime.** An `Expr` is trivially copyable and never allocates memory for
/// itself. A constant contains its whole formula, so it is always valid: as a
/// `constexpr` variable at namespace scope, inside a lambda and at run time. The
/// exception is a constant with a `Table`, which it refers to: it is valid only as
/// long as the table, so declare tables as `Table` describes. An expression with
/// variables refers to the formula that is being built, and is valid only while
/// the lambda that received the variables runs.
///
/// The room for a constant makes an `Expr` up to a few kilobytes large. That
/// costs nothing when a `function` is called with numbers, because no `Expr` is
/// left then.
///
/// @code
/// constexpr auto area = function([](Expr width, Expr height) {
///   const Expr border{ 2 };
///   return (width - border) * (height - border);
/// });
/// const double result = area(5.0, 4.0);  // 6.0
/// @endcode
class Expr
{
public:
  /// @brief Creates the constant 0, for example to start a sum.
  ///
  /// @code
  /// constexpr auto series = function([](Expr x) {
  ///   Expr sum;
  ///   Expr power{ 1 };
  ///   for (int term = 0; term < 3; ++term) {
  ///     power *= x;
  ///     sum += power;
  ///   }
  ///   return sum;  // x + x^2 + x^3
  /// });
  /// const double result = series(2.0);  // 14.0
  /// @endcode
  constexpr Expr() = default;

  /// @brief Creates an exact integer constant.
  /// @param value The integer.
  /// @throws expression_error if `value` is outside -(2^63 - 1) to 2^63 - 1.
  template<integer_number T> explicit constexpr Expr([[maybe_unused]] T value)
  {
    std::abort();// STUB(#5)
  }

  /// @brief Creates a `double` constant, which is not exact even if its value is whole.
  /// @param value The value; a `long double` does not compile where it would lose digits.
  /// @throws expression_error if `value` is infinite or not a number.
  template<double_number T> explicit constexpr Expr([[maybe_unused]] T value)
  {
    std::abort();// STUB(#5)
  }

  /// @brief Creates a constant from a number, such as an exact fraction.
  /// @param value The number.
  /// @throws expression_error if `value` is infinite or not a number.
  explicit constexpr Expr([[maybe_unused]] const Number &value)
  {
    std::abort();// STUB(#5)
  }

  /// @brief Adds an expression or a number to this one.
  /// @param rhs The expression to add.
  /// @return This expression, changed.
  /// @throws expression_error for a mistake, as listed for the class.
  template<expression_like Rhs> constexpr Expr &operator+=([[maybe_unused]] Rhs rhs) &
  {
    *this = Expr{};
    std::abort();// STUB(#5)
  }

  /// @brief Subtracts an expression or a number from this one.
  /// @param rhs The expression to subtract.
  /// @return This expression, changed.
  /// @throws expression_error for a mistake, as listed for the class.
  template<expression_like Rhs> constexpr Expr &operator-=([[maybe_unused]] Rhs rhs) &
  {
    *this = Expr{};
    std::abort();// STUB(#5)
  }

  /// @brief Multiplies this expression by another one or by a number.
  /// @param rhs The expression to multiply by.
  /// @return This expression, changed.
  /// @throws expression_error for a mistake, as listed for the class.
  template<expression_like Rhs> constexpr Expr &operator*=([[maybe_unused]] Rhs rhs) &
  {
    *this = Expr{};
    std::abort();// STUB(#5)
  }

  /// @brief Divides this expression by another one or by a number.
  /// @param rhs The denominator.
  /// @return This expression, changed.
  /// @throws expression_error if `rhs` is the constant 0, or for another
  /// mistake, as listed for the class.
  template<expression_like Rhs> constexpr Expr &operator/=([[maybe_unused]] Rhs rhs) &
  {
    *this = Expr{};
    std::abort();// STUB(#5)
  }

  /// @brief Negates an expression.
  /// @param operand The expression.
  /// @return The negated expression.
  /// @throws expression_error for a mistake, as listed for the class.
  [[nodiscard]] friend constexpr Expr operator-([[maybe_unused]] Expr operand)
  {
    std::abort();// STUB(#5)
  }

  /// @brief Adds two expressions; either may be a number.
  /// @param lhs The first expression.
  /// @param rhs The second expression.
  /// @return The sum.
  /// @throws expression_error for a mistake, as listed for the class.
  template<class Lhs, class Rhs>
    requires detail::symbolic_arguments<Lhs, Rhs>
  [[nodiscard]] friend constexpr Expr operator+([[maybe_unused]] Lhs lhs, [[maybe_unused]] Rhs rhs)
  {
    std::abort();// STUB(#5)
  }

  /// @brief Subtracts two expressions; either may be a number.
  /// @param lhs The expression to subtract from.
  /// @param rhs The expression to subtract.
  /// @return The difference.
  /// @throws expression_error for a mistake, as listed for the class.
  template<class Lhs, class Rhs>
    requires detail::symbolic_arguments<Lhs, Rhs>
  [[nodiscard]] friend constexpr Expr operator-([[maybe_unused]] Lhs lhs, [[maybe_unused]] Rhs rhs)
  {
    std::abort();// STUB(#5)
  }

  /// @brief Multiplies two expressions; either may be a number.
  /// @param lhs The first expression.
  /// @param rhs The second expression.
  /// @return The product.
  /// @throws expression_error for a mistake, as listed for the class.
  template<class Lhs, class Rhs>
    requires detail::symbolic_arguments<Lhs, Rhs>
  [[nodiscard]] friend constexpr Expr operator*([[maybe_unused]] Lhs lhs, [[maybe_unused]] Rhs rhs)
  {
    std::abort();// STUB(#5)
  }

  /// @brief Divides two expressions; either may be a number.
  /// @param lhs The numerator.
  /// @param rhs The denominator.
  /// @return The quotient; an exact fraction if both are exact numbers.
  /// @throws expression_error if `rhs` is the constant 0, or for another
  /// mistake, as listed for the class.
  template<class Lhs, class Rhs>
    requires detail::symbolic_arguments<Lhs, Rhs>
  [[nodiscard]] friend constexpr Expr operator/([[maybe_unused]] Lhs lhs, [[maybe_unused]] Rhs rhs)
  {
    std::abort();// STUB(#5)
  }
};

}// namespace fluxion

#endif

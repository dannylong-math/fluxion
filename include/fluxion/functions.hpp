#ifndef FLUXION_FUNCTIONS_HPP
#define FLUXION_FUNCTIONS_HPP

/// @file
/// @brief Math functions of expressions.
///
/// Inside a lambda they need no `fluxion::` and no `using`, because they are
/// found by the type of their argument: `exp(-x)`. A call with only numbers,
/// such as `exp(2.0)`, is the one from `<cmath>`: it gives a `double`, and may
/// not compile in a formula, because that is evaluated while compiling.
/// `exp(Expr{ 2 })` is a constant that is computed in the number type of the
/// call; `Expr` describes how long constants are valid and how large they can be.
///
/// All functions are real functions, with angles in radians. They are
/// simplified as such: `log(exp(x))` is `x`. At run time, an argument outside
/// the real domain of a function, such as -1 for `log`, gives what the function
/// of the number type gives, such as NaN. Facts that `assume` states make the
/// domain of a formula smaller; `domain.hpp` says what happens outside of it.
///
/// The functions throw `expression_error` for the mistakes listed for `Expr`,
/// such as a number outside the domain. They do not check a constant that is
/// itself a formula, such as `1 - exp(Expr{ 2 })`.
///
/// When a function is called with numbers, `MathOverrides` decides which
/// function of the number type computes each of them.
///
/// Some rules hold only where the sign of an argument is known, as for `cbrt`
/// below. `domain.hpp` describes how Fluxion knows it: from the facts that `assume`
/// states, from the numbers and tables in the argument, and from its operations.
///
/// `select`, `min`, `max` and `abs` choose between formulas, by a `Condition` from
/// `domain.hpp`. Their derivatives are taken branch by branch, see `select`.

#include <fluxion/domain.hpp>
#include <fluxion/expr.hpp>

#include <cstdlib>

namespace fluxion {

/// @brief The sine and the cosine of one angle, as a combined `sincos` function returns them.
///
/// @code
/// const SinCos<double> result{ .sin = 0.0, .cos = 1.0 };  // of the angle 0
/// @endcode
///
/// @tparam T The number type.
template<class T> struct SinCos
{
  T sin;///< the sine
  T cos;///< the cosine
};

/// @brief Replaces math functions of a number type, for example with those of a vector math library.
///
/// Where a formula needs `exp` of a number of type `T`, the call uses the
/// first of these that exists:
/// 1. `MathOverrides<T>::exp(x)`, if you specialize this template.
/// 2. `std::exp(x)`, if `T` is a `std::floating_point` type: `float`, `double`,
///    `long double` or an extended one of `<stdfloat>`, such as `std::float64_t`.
/// 3. `exp(x)`, found by argument-dependent lookup: a function in the namespace
///    of `T`. `std::experimental::simd` brings all of them, and `std::complex` all
///    but `cbrt`, `expm1` and `log1p`.
///
/// If there is none, the call does not compile. Fluxion never converts `x` to
/// `double` to use `<cmath>`, because that could lose a part of it. So a formula
/// with `cbrt`, `expm1` or `log1p` compiles for a `std::complex` type only if you
/// specialize `MathOverrides` for it with that function.
///
/// **For a number type of your own**, write the functions in its namespace; you
/// do not need this template. **For any other type**, specialize it, with the
/// functions that you want to replace as static members. All others are found
/// as before. Fluxion itself never specializes it.
///
/// @code
/// using Lanes = std::experimental::native_simd<double>;
/// template<> struct fluxion::MathOverrides<Lanes>
/// {
///   static Lanes exp(const Lanes &x) { return vector_library::exp(x); }
/// };
/// @endcode
///
/// The specialization has to be declared before the first call with that type,
/// and be the same in every source file of the program. The compiler does not
/// notice if it is missing in one of them, so keep it in the header that
/// declares the number type.
///
/// **The functions** are `sqrt`, `cbrt`, `exp`, `expm1`, `log`, `log1p`, `sin`, `cos`,
/// `tan`, `asin`, `acos`, `atan`, `sinh`, `cosh` and `tanh` of one argument,
/// `pow(base, exponent)`, and:
/// - `sincos(x)`, which is optional. It computes the sine and the cosine of one
///   angle together, and returns a `SinCos<T>` or another type with the members
///   `sin` and `cos`. Without it, `sin` and `cos` are called one by one.
/// - `select(condition, a, b)`, which returns `a` where the condition holds and
///   `b` elsewhere. The condition is what a comparison of two `T` returns. Both
///   values are already computed. `select`, `min`, `max`, `abs` and `xlogx` of
///   expressions use it. Without it, `condition ? a : b` is used, so
///   only a type whose comparisons do not give a `bool`, such as a SIMD type,
///   needs it. `<fluxion/simd.hpp>` has it for `std::experimental::simd`.
///
/// Each takes constant values of type `T` and returns a type that converts to
/// `T`. A member of `MathOverrides` with one of these names that cannot be called
/// like this does not compile, instead of being ignored. The functions must
/// have no side effects, because Fluxion decides how often they are called. A
/// call can be a constant expression only if they are `constexpr`.
///
/// **What a number type needs** follows from the formula as it is written:
/// - `+ - * /` and `pow` with an exact integer as exponent need no function.
/// - `sqrt`, and `pow` with an exact fraction as exponent whose denominator is a
///   power of two, such as `Expr{ 3 } / 2`, need `sqrt`, or `pow` if there is no
///   `sqrt`. Fluxion does not distinguish `sqrt(x)` from `x^(1/2)`, and computes
///   `x^(1/4)` as `sqrt(sqrt(x))` if there is no `pow`.
/// - `pow` with any other exponent, such as `Expr{ 1 } / 3`, a `double` such as 2.0
///   or an entry of a `Table`, needs `pow`. An exception are the exponents that
///   `unroll` turns into whole numbers: they count as exact integers.
/// - `xlogx` needs `log`, the comparison `==` and, if that does not give a `bool`,
///   `select`.
/// - `select` needs the comparison of its condition, and `min`, `max` and `abs` need
///   `<`. If the comparison does not give a `bool`, they need `select` too.
/// - Every other function needs the one with its name. `sincos` does not stand in
///   for `sin` or `cos`, `pow` not for `cbrt`, `exp` not for `expm1`, and `log` not
///   for `log1p`.
///
/// A derivative needs at most the functions of its formula and these:
/// - `cos` for `sin`, `sin` for `cos`, `cosh` for `sinh` and `sinh` for `cosh`
/// - `sqrt`, or `pow` if there is no `sqrt`, for `asin` and `acos`
/// - `exp` for `expm1`
/// - `log` for a power whose exponent depends on the variable
/// - nothing more for `sqrt`, `cbrt`, `exp`, `log`, `log1p`, `xlogx`, `tan`, `atan`, `tanh`,
///   `select`, `min`, `max`, `abs` and other powers
///
/// The same holds for a derivative of a derivative. Simplifying a formula can
/// only remove functions from these lists, as in `log(exp(x))`, and never adds one.
///
/// **More functions allow faster code.** Fluxion computes a formula with other
/// functions than these only if the number type has them: `exp(n * log(x))`
/// replaces `x^n` only if there are both `exp` and `log`. Where x is known not to
/// be negative, `cbrt(x)` and `x^(1/3)` can replace each other in the same way. So
/// the costs in `Options` change how fast a formula is, and never which functions
/// it needs. `expm1` and `log1p` are never computed with `exp` and `log`, nor the
/// other way round, because that would lose digits.
///
/// **A replacement is not bypassed.** Where a formula needs a function that
/// `MathOverrides<T>` has, Fluxion computes that part with other functions only if
/// `MathOverrides<T>` has those too. Arithmetic is always allowed, as in
/// `sqrt(x) * sqrt(x)`, which is `x`. So if `MathOverrides<T>` has
/// - `sin` or `cos` but no `sincos`, then a `sincos` found elsewhere is not used
/// - `pow` but not both `exp` and `log`, then `x^n` is not computed with those two
/// - only one of `cbrt` and `pow`, then that one is not replaced by the other
///
/// A replaced `exp` or `log` is not used for `expm1` or `log1p`; replace those too.
/// The powers that need `sqrt` count as `sqrt` here. So replace `sqrt` to change
/// how they are computed; a replaced `pow` is used for them only if `T` has no `sqrt`.
///
/// @tparam T The number type, exactly as a call computes in it.
template<class T> struct MathOverrides
{
};

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief The math functions that an optional header of Fluxion adds for a number type.
  ///
  /// They are used if `MathOverrides` has none, and before any other. They are
  /// separate from it so that a user can replace one function and keep these.
  /// They are not replacements, so a `sincos` here is not used if `MathOverrides`
  /// has only `sin` or `cos`.
  ///
  /// @code
  /// template<class T, class Abi> struct BuiltinMath<std::experimental::simd<T, Abi>>;  // in simd.hpp
  /// @endcode
  ///
  /// @tparam T The number type.
  template<class T> struct BuiltinMath
  {
  };

}// namespace detail

/// @brief Square root.
///
/// @code
/// constexpr auto root = function([](Expr x) { return sqrt(x); });
/// const double result = root(9.0);  // 3.0
/// @endcode
///
/// @param x The argument, 0 or greater.
/// @return The square root, 0 or greater.
/// @throws expression_error if `x` is a negative number.
[[nodiscard]] constexpr Expr sqrt([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Cube root, also of a negative number.
///
/// This is not the same as `pow(x, Expr{ 1 } / 3)`, which is NaN for a negative x.
/// Fluxion replaces neither by the other, also not inside a larger power such as
/// `pow(cbrt(x), 2)`, unless it knows that x is not negative.
///
/// `cbrt(pow(x, 3))` and `pow(cbrt(x), 3)` are `x`. The derivative is
/// `1 / (3 * pow(cbrt(x), 2))`, which is infinite at x = 0.
///
/// @code
/// constexpr auto root = function([](Expr x) { return cbrt(x); });
/// const double result = root(-8.0);  // -2.0
/// @endcode
///
/// @param x The argument, any real number.
/// @return The real cube root, with the sign of `x`.
[[nodiscard]] constexpr Expr cbrt([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Raises an expression to a power.
///
/// `x^0` is 1, also for x = 0. Write a fractional exponent as `Expr{ 1 } / 3`,
/// because C++ computes `1 / 3` as the integer 0. As in `<cmath>`, a negative
/// base with an exponent that is not an integer gives NaN at run time. Use `cbrt`
/// for the cube root of a number that can be negative.
///
/// A number to the power of an exact integer is computed at once, like the
/// product it stands for: `pow(Expr{ 2 }, 10)` is the exact 1024. An exact power
/// that overflows is a mistake, and is never rounded to a `double` instead: write
/// `pow(Expr{ 10.0 }, 30)` for a `double`. With any other exponent the power
/// stays a formula, as in `pow(2, Expr{ 1 } / 3)`.
///
/// @code
/// constexpr auto cube = function([](Expr x) { return pow(x, 3); });
/// const double result = cube(2.0);  // 8.0
/// @endcode
///
/// @param base The base: an expression, or a number if the exponent is an expression.
/// @param exponent The exponent: a number or an expression.
/// @return `base` to the power of `exponent`.
/// @throws expression_error if both are numbers and the base is 0 with a
/// negative exponent, or negative with an exponent that is not an integer; if
/// the power is computed at once and its exact value overflows, as in
/// `pow(Expr{ 10 }, 30)`, or its `double` value is infinite; or for another
/// mistake, as listed for `Expr`.
template<class Base, class Exponent>
  requires detail::symbolic_arguments<Base, Exponent>
[[nodiscard]] constexpr Expr pow([[maybe_unused]] Base base, [[maybe_unused]] Exponent exponent)
{
  std::abort();// STUB(#8)
}

/// @brief The exponential function, e to the power of x.
///
/// @code
/// constexpr auto decay = function([](Expr t) { return exp(-t); });
/// const double result = decay(0.0);  // 1.0
/// @endcode
///
/// @param x The exponent.
/// @return The exponential.
[[nodiscard]] constexpr Expr exp([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief The exponential function minus 1, accurate also for x near 0.
///
/// There, `exp(x) - 1` loses digits, because `exp(x)` is rounded to a number near 1.
/// Fluxion keeps the accuracy: it never rewrites `expm1(x)` to `exp(x) - 1`. The
/// opposite does not happen either, so write `expm1(x)` where x can be small.
///
/// `expm1(log1p(x))` is not simplified to `x`, because it is NaN for x < -1. The
/// opposite, `log1p(expm1(x))`, is `x`.
///
/// @code
/// constexpr auto growth = function([](Expr rate) { return expm1(rate); });
/// const double result = growth(1.0e-20);  // 1.0e-20, where exp(rate) - 1 gives 0.0
/// @endcode
///
/// @param x The exponent.
/// @return The exponential minus 1.
[[nodiscard]] constexpr Expr expm1([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Natural logarithm.
///
/// @code
/// constexpr auto logarithm = function([](Expr x) { return log(x); });
/// const double result = logarithm(1.0);  // 0.0
/// @endcode
///
/// @param x The argument, greater than 0.
/// @return The logarithm to base e.
/// @throws expression_error if `x` is a number that is 0 or negative.
[[nodiscard]] constexpr Expr log([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Natural logarithm of 1 + x, accurate also for x near 0.
///
/// There, `log(1 + x)` loses digits, because `1 + x` is rounded to a number near 1.
/// Fluxion keeps the accuracy: it never rewrites `log1p(x)` to `log(1 + x)`. The
/// opposite does not happen either, so write `log1p(x)` where x can be small.
///
/// `log1p(expm1(x))` is `x`. The opposite, `expm1(log1p(x))`, is not simplified,
/// because it is NaN for x < -1.
///
/// @code
/// constexpr auto log_growth = function([](Expr growth) { return log1p(growth); });
/// const double result = log_growth(1.0e-20);  // 1.0e-20, where log(1 + growth) gives 0.0
/// @endcode
///
/// @param x The argument, greater than -1.
/// @return The logarithm of 1 + x to base e.
/// @throws expression_error if `x` is a number that is -1 or less.
[[nodiscard]] constexpr Expr log1p([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief x * log(x), with its limit 0 at x = 0.
///
/// Written as a product, the value at 0 would be NaN. The derivative is
/// `log(x) + 1`, which is minus infinity there.
///
/// @code
/// constexpr auto entropy = function([](Expr x) { return -xlogx(x) - xlogx(1 - x); });
/// const double result = entropy(0.0);  // 0.0
/// @endcode
///
/// @param x The argument, 0 or greater.
/// @return The product; 0 for x = 0.
/// @throws expression_error if `x` is a negative number.
[[nodiscard]] constexpr Expr xlogx([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Sine.
///
/// @code
/// constexpr auto wave = function([](Expr t) { return sin(t); });
/// const double result = wave(0.0);  // 0.0
/// @endcode
///
/// @param x The angle in radians.
/// @return The sine.
[[nodiscard]] constexpr Expr sin([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Cosine.
///
/// @code
/// constexpr auto wave = function([](Expr t) { return cos(t); });
/// const double result = wave(0.0);  // 1.0
/// @endcode
///
/// @param x The angle in radians.
/// @return The cosine.
[[nodiscard]] constexpr Expr cos([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Tangent.
///
/// @code
/// constexpr auto slope = function([](Expr angle) { return tan(angle); });
/// const double result = slope(0.0);  // 0.0
/// @endcode
///
/// @param x The angle in radians.
/// @return The tangent.
[[nodiscard]] constexpr Expr tan([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Inverse sine.
///
/// @code
/// constexpr auto angle = function([](Expr height) { return asin(height); });
/// const double result = angle(0.0);  // 0.0
/// @endcode
///
/// @param x The sine, from -1 to 1.
/// @return The angle in radians, from -pi/2 to pi/2.
/// @throws expression_error if `x` is a number outside -1 to 1.
[[nodiscard]] constexpr Expr asin([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Inverse cosine.
///
/// @code
/// constexpr auto angle = function([](Expr width) { return acos(width); });
/// const double result = angle(1.0);  // 0.0
/// @endcode
///
/// @param x The cosine, from -1 to 1.
/// @return The angle in radians, from 0 to pi.
/// @throws expression_error if `x` is a number outside -1 to 1.
[[nodiscard]] constexpr Expr acos([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Inverse tangent.
///
/// @code
/// constexpr auto angle = function([](Expr slope) { return atan(slope); });
/// const double result = angle(0.0);  // 0.0
/// @endcode
///
/// @param x The tangent.
/// @return The angle in radians, from -pi/2 to pi/2.
[[nodiscard]] constexpr Expr atan([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Hyperbolic sine.
///
/// @code
/// constexpr auto odd_part = function([](Expr x) { return sinh(x); });
/// const double result = odd_part(0.0);  // 0.0
/// @endcode
///
/// @param x The argument.
/// @return The hyperbolic sine.
[[nodiscard]] constexpr Expr sinh([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Hyperbolic cosine.
///
/// @code
/// constexpr auto chain = function([](Expr x) { return cosh(x); });
/// const double result = chain(0.0);  // 1.0
/// @endcode
///
/// @param x The argument.
/// @return The hyperbolic cosine.
[[nodiscard]] constexpr Expr cosh([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Hyperbolic tangent.
///
/// @code
/// constexpr auto step = function([](Expr x) { return tanh(x); });
/// const double result = step(0.0);  // 0.0
/// @endcode
///
/// @param x The argument.
/// @return The hyperbolic tangent, from -1 to 1.
[[nodiscard]] constexpr Expr tanh([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#8)
}

/// @brief Chooses between two formulas by a condition, as for a form that changes at a critical temperature.
///
/// The result is `chosen` where the condition holds and `otherwise` elsewhere. There
/// is no branch at run time: a call computes the values it needs and then chooses
/// with the `select` of `MathOverrides`, so the condition may differ from lane to
/// lane of a SIMD type. Fluxion may also compute only the value that is chosen,
/// which changes how long a call takes, but not its result. Neither value can
/// change the other: a NaN in the one that is not chosen does not reach the result.
///
/// **Derivatives are taken branch by branch:** the derivative is
/// `select(condition, derivative of chosen, derivative of otherwise)`. At the point
/// where the condition changes, it is the derivative of the value that is chosen
/// there, so the condition decides: with `x > 0` it is that of `otherwise` at x = 0,
/// with `x >= 0` that of `chosen`. The jump itself adds nothing, so the derivative of
/// a step is 0 everywhere. A NaN or infinity in the derivative of the value that is
/// not chosen never reaches the result either.
///
/// A condition that the domain decides leaves only one of the two formulas. The
/// facts of a `Function` inserted into one of them apply only where it is chosen,
/// and so do not decide the condition, see `assume`. Only those are limited so:
/// facts stated in a plain C++ function that the lambda calls are the lambda's own
/// and apply everywhere. They can decide the condition, or contradict the facts of
/// the other value. To limit the facts of a helper to its value, make the helper
/// with `function()` and insert it. To choose among more than two, nest calls.
///
/// @code
/// constexpr double critical = 190.56;
/// constexpr auto alpha = function([](Expr t) {
///   return select(t > critical, exp(1 - t / critical), pow(2 - sqrt(t / critical), 2));
/// });
/// const double result = alpha(300.0);  // the first formula
/// @endcode
///
/// @param condition The comparison that decides, from expressions of the same function.
/// @param chosen The value where the condition holds: an expression or a number.
/// @param otherwise The value elsewhere: an expression or a number.
/// @return The chosen value.
/// @throws expression_error if the condition and the values belong to different
/// functions, or for another mistake, as listed for `Expr`.
template<expression_like Chosen, expression_like Otherwise>
[[nodiscard]] constexpr Expr
  select([[maybe_unused]] Condition condition, [[maybe_unused]] Chosen chosen, [[maybe_unused]] Otherwise otherwise)
{
  std::abort();// STUB(#29)
}

/// @brief The smaller of two expressions.
///
/// The derivative is that of the smaller one. Where both are equal, it is the
/// mean of both derivatives, so that it does not depend on the order of the
/// arguments: `min(x, -x)` has the derivative 0 at x = 0. If an argument is NaN at
/// run time, the result is NaN or the other argument. A domain in which one is
/// always strictly smaller leaves only that one, see `assume`.
///
/// This overload is not a template, so it is chosen over `std::min` too: generic
/// code for numbers and expressions can use the usual `using std::min;` and call
/// `min(a, b)` unqualified, as `alpha_function_example.cpp` does with `max`.
///
/// @code
/// constexpr auto lower = function([](Expr x, Expr y) { return min(x, y); });
/// const double result = lower(1.0, 2.0);  // 1.0
/// @endcode
///
/// @param lhs One expression.
/// @param rhs The other expression.
/// @return The smaller one.
/// @throws expression_error if the expressions belong to different functions.
[[nodiscard]] constexpr Expr min([[maybe_unused]] Expr lhs, [[maybe_unused]] Expr rhs)
{
  std::abort();// STUB(#29)
}

/// @brief The smaller of an expression and a number.
///
/// It is the same as with two expressions, the number made an `Expr`.
///
/// @code
/// constexpr auto capped = function([](Expr x) { return min(x, 1); });
/// const double result = capped(3.0);  // 1.0
/// @endcode
///
/// @param lhs An expression, or a number if `rhs` is an expression.
/// @param rhs A number if `lhs` is an expression, or else an expression.
/// @return The smaller one.
/// @throws expression_error for a mistake, as listed for `Expr`.
template<class Lhs, class Rhs>
  requires detail::symbolic_arguments<Lhs, Rhs>
[[nodiscard]] constexpr Expr min([[maybe_unused]] Lhs lhs, [[maybe_unused]] Rhs rhs)
{
  std::abort();// STUB(#29)
}

/// @brief The larger of two expressions.
///
/// The derivative is that of the larger one, and the mean of both where they are
/// equal, as for `min`. If an argument is NaN at run time, the result is NaN or the
/// other argument. A domain removes it as it removes `min`.
///
/// This overload is not a template, so it is chosen over `std::max` too: generic
/// code for numbers and expressions can use the usual `using std::max;` and call
/// `max(a, b)` unqualified, as `alpha_function_example.cpp` does.
///
/// @code
/// constexpr auto upper = function([](Expr x, Expr y) { return max(x, y); });
/// const double result = upper(1.0, 2.0);  // 2.0
/// @endcode
///
/// @param lhs One expression.
/// @param rhs The other expression.
/// @return The larger one.
/// @throws expression_error if the expressions belong to different functions.
[[nodiscard]] constexpr Expr max([[maybe_unused]] Expr lhs, [[maybe_unused]] Expr rhs)
{
  std::abort();// STUB(#29)
}

/// @brief The larger of an expression and a number.
///
/// It is the same as with two expressions, the number made an `Expr`.
///
/// @code
/// constexpr auto clipped = function([](Expr x) { return max(x, 0); });
/// const double result = clipped(-2.0);  // 0.0
/// @endcode
///
/// @param lhs An expression, or a number if `rhs` is an expression.
/// @param rhs A number if `lhs` is an expression, or else an expression.
/// @return The larger one.
/// @throws expression_error for a mistake, as listed for `Expr`.
template<class Lhs, class Rhs>
  requires detail::symbolic_arguments<Lhs, Rhs>
[[nodiscard]] constexpr Expr max([[maybe_unused]] Lhs lhs, [[maybe_unused]] Rhs rhs)
{
  std::abort();// STUB(#29)
}

/// @brief Absolute value.
///
/// It is `max(x, -x)`, so its derivative is -1 or 1, and 0 at x = 0. Where `x` is
/// known to be positive, or negative, it is `x` or `-x`; `x >= 0` is not enough,
/// see `assume`. The sign of the result for x = -0.0 is not specified.
///
/// Like `min` and `max`, it is not a template, so `using std::abs;` and an
/// unqualified `abs(x)` choose it for an expression.
///
/// @code
/// constexpr auto size = function([](Expr x) { return abs(x); });
/// const double result = size(-2.0);  // 2.0
/// @endcode
///
/// @param x The argument.
/// @return The absolute value, 0 or greater.
[[nodiscard]] constexpr Expr abs([[maybe_unused]] Expr x)
{
  std::abort();// STUB(#29)
}

}// namespace fluxion

#endif

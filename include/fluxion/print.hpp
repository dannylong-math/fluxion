#ifndef FLUXION_PRINT_HPP
#define FLUXION_PRINT_HPP

/// @file
/// @brief Writes expressions as text.

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/options.hpp>

#include <concepts>
#include <cstdlib>
#include <string>
#include <string_view>

namespace fluxion {

/// @brief Writes an expression as text, for debugging and tests.
///
/// The text shows the simplified expression, so it can differ from the formula
/// as it was written. It uses `+ - * /`, `^` for powers, the names in
/// `functions.hpp` and no more parentheses than needed. Exact numbers print as
/// integers and fractions, such as `1/3`. A `double` prints with the fewest
/// digits that give the same value back and always with a point or an
/// exponent, such as `2.0`. A constant that stays a formula prints as one, such
/// as `exp(2)`. Variables are named `x0`, `x1` and so on, in the
/// order of the lambda's parameters.
///
/// The text is the same with every compiler, but may change between versions of
/// Fluxion: do not parse it.
///
/// The component of a vector prints as `x0(i)` or `x0(0)`, and a sum as
/// `sum(i, x0(i)^2)`. Fluxion names the indices `i`, `j`, `k` and so on, whatever
/// they are called in the lambda, and the tables `t0`, `t1` and so on, in the
/// order in which they appear in the text.
///
/// @code
/// static_assert(to_string(Expr{ 2 } / 6) == "1/3");
/// @endcode
///
/// @param expression The expression.
/// @return The text.
[[nodiscard]] constexpr std::string to_string([[maybe_unused]] Expr expression)
{
  std::abort();// STUB(#9)
}

/// @brief Writes the formula behind a function as text, for debugging and tests.
///
/// It is written as described for a single expression. C++ does not tell a
/// library the names of a lambda's parameters, so pass them to see them in the
/// text. Every `Function` can be printed, because `function()` accepts only
/// lambdas that are formulas. A vector or a matrix prints as the formula of its
/// component with the index `i`, or `i` and `j`. If `unroll` wrote it out, it prints
/// as a list of its components in braces, and a matrix as a list of such rows.
///
/// @code
/// constexpr auto twice = function([](Expr speed) { return speed + speed; });
/// static_assert(to_string(twice) == "2*x0");
/// static_assert(to_string(twice, "v") == "2*v");
/// @endcode
///
/// @param function The function.
/// @param names Either nothing, or one name for each parameter of the lambda that is not an `Index`.
/// @return The text.
template<class Lambda, Options Settings, std::convertible_to<std::string_view>... Names>
  requires(sizeof...(Names) == 0 || detail::takes_arguments<Lambda, sizeof...(Names)>)
[[nodiscard]] constexpr std::string to_string([[maybe_unused]] const Function<Lambda, Settings> &function,
  [[maybe_unused]] const Names &...names)
{
  using Formula = detail::SignatureOf<Lambda>;
  if constexpr (Formula::matrices) {
    std::abort();// STUB(#17)
  }
  if constexpr (detail::vector_symbol<typename Formula::Result>) {
    std::abort();// STUB(#15)
  }
  if constexpr (Formula::components) {
    std::abort();// STUB(#11)
  }
  std::abort();// STUB(#9)
}

}// namespace fluxion

#endif

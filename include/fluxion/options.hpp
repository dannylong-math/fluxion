#ifndef FLUXION_OPTIONS_HPP
#define FLUXION_OPTIONS_HPP

/// @file
/// @brief What can be tuned about a function: the costs of operations and the limit on scratch memory.

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>

namespace fluxion {

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief The default costs, in units of one addition.
  ///
  /// Rough values for `double`, from timing the functions of glibc. They are to
  /// be refined with the benchmarks.
  ///
  /// @code
  /// static_assert(OperationCosts{}.exp == DefaultCosts::exp);
  /// @endcode
  struct DefaultCosts
  {
    static constexpr double add = 1;///< default of `OperationCosts::add`
    static constexpr double multiply = 1;///< default of `OperationCosts::multiply`
    static constexpr double divide = 4;///< default of `OperationCosts::divide`
    static constexpr double select = 2;///< default of `OperationCosts::select`
    static constexpr double sqrt = 5;///< default of `OperationCosts::sqrt`
    static constexpr double cbrt = 60;///< default of `OperationCosts::cbrt`
    static constexpr double pow = 50;///< default of `OperationCosts::pow`
    static constexpr double exp = 20;///< default of `OperationCosts::exp`
    static constexpr double expm1 = 30;///< default of `OperationCosts::expm1`
    static constexpr double log = 20;///< default of `OperationCosts::log`
    static constexpr double log1p = 30;///< default of `OperationCosts::log1p`
    static constexpr double sin = 30;///< default of `OperationCosts::sin`
    static constexpr double cos = 30;///< default of `OperationCosts::cos`
    static constexpr double sincos = 45;///< default of `OperationCosts::sincos`
    static constexpr double tan = 35;///< default of `OperationCosts::tan`
    static constexpr double asin = 25;///< default of `OperationCosts::asin`
    static constexpr double acos = 25;///< default of `OperationCosts::acos`
    static constexpr double atan = 25;///< default of `OperationCosts::atan`
    static constexpr double sinh = 50;///< default of `OperationCosts::sinh`
    static constexpr double cosh = 25;///< default of `OperationCosts::cosh`
    static constexpr double tanh = 50;///< default of `OperationCosts::tanh`
  };

  /// @brief The default of `Options::scratch_limit`: 64 kB, in bytes.
  inline constexpr std::size_t default_scratch_limit = 65536;

}// namespace detail

/// @brief How long each operation takes, compared with the others.
///
/// Fluxion can often compute a formula in several ways. It adds up these
/// costs and picks the cheapest, where work that is needed anyway counts as
/// free. It considers only functions that the number type has, see
/// `MathOverrides`. The costs change which operations are used, and with them the
/// last digits of a result. They change neither the formula nor the functions
/// that a number type must have for it.
///
/// Only the ratios matter. The defaults are rough values for `double` on a
/// desktop processor, in units of one addition. They may be refined, but an
/// addition stays 1, so costs that you set keep their meaning. Every cost must
/// be finite and 0 or greater.
///
/// Comparisons, `min`, `max` and `abs` count as `select`. A power with an integer
/// exponent can be computed with `multiply` and `divide` alone.
///
/// @code
/// constexpr OperationCosts costs{ .exp = 8, .log = 8 };  // a vector math library; the others keep their defaults
/// @endcode
struct OperationCosts
{
  double add = detail::DefaultCosts::add;///< `x + y`, `x - y` and `-x`
  double multiply = detail::DefaultCosts::multiply;///< `x * y`
  double divide = detail::DefaultCosts::divide;///< `x / y`
  double select = detail::DefaultCosts::select;///< a comparison and the choice between two values
  double sqrt = detail::DefaultCosts::sqrt;///< square root
  double cbrt = detail::DefaultCosts::cbrt;///< cube root
  double pow = detail::DefaultCosts::pow;///< a power with any exponent
  double exp = detail::DefaultCosts::exp;///< exponential function
  double expm1 = detail::DefaultCosts::expm1;///< exponential function minus 1
  double log = detail::DefaultCosts::log;///< natural logarithm
  double log1p = detail::DefaultCosts::log1p;///< natural logarithm of 1 + x
  double sin = detail::DefaultCosts::sin;///< sine alone
  double cos = detail::DefaultCosts::cos;///< cosine alone
  double sincos = detail::DefaultCosts::sincos;///< sine and cosine of one argument; used only if the number type
                                               ///< computes them together
  double tan = detail::DefaultCosts::tan;///< tangent
  double asin = detail::DefaultCosts::asin;///< inverse sine
  double acos = detail::DefaultCosts::acos;///< inverse cosine
  double atan = detail::DefaultCosts::atan;///< inverse tangent
  double sinh = detail::DefaultCosts::sinh;///< hyperbolic sine
  double cosh = detail::DefaultCosts::cosh;///< hyperbolic cosine
  double tanh = detail::DefaultCosts::tanh;///< hyperbolic tangent
};

/// @brief The settings of a function, given as `function<options>(lambda)`.
///
/// Name the members that you want to change; the others keep their defaults.
///
/// **For a whole project**, declare one constant in a header of your own and
/// use it for every function. There is no global switch, so a library that uses
/// Fluxion keeps its own settings.
///
/// @code
/// inline constexpr Options project_options{ .costs = { .exp = 8, .log = 8 } };
/// constexpr auto decay = function<project_options>([](Expr t) { return exp(-t); });
/// @endcode
struct Options
{
  /// The costs by which Fluxion picks the operations.
  OperationCosts costs{};

  /// The most stack memory, in bytes, that one call may use for intermediate
  /// results: 64 kB by default. Arguments and results do not count. The need is
  /// known while compiling and grows with the size of the number type. A call
  /// that needs more does not compile, so it cannot overflow the stack.
  std::size_t scratch_limit = detail::default_scratch_limit;
};

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief Checks that every cost is finite and not negative.
  ///
  /// @code
  /// static_assert(valid_costs(OperationCosts{}));
  /// static_assert(!valid_costs(OperationCosts{ .exp = -1 }));
  /// @endcode
  ///
  /// @param costs The costs.
  /// @return Whether all of them can be used.
  [[nodiscard]] constexpr bool valid_costs(const OperationCosts &costs) noexcept
  {
    const std::array values{
      costs.add,
      costs.multiply,
      costs.divide,
      costs.select,
      costs.sqrt,
      costs.cbrt,
      costs.pow,
      costs.exp,
      costs.expm1,
      costs.log,
      costs.log1p,
      costs.sin,
      costs.cos,
      costs.sincos,
      costs.tan,
      costs.asin,
      costs.acos,
      costs.atan,
      costs.sinh,
      costs.cosh,
      costs.tanh,
    };
    static_assert(sizeof(values) == sizeof(OperationCosts), "every cost has to be checked");
    // A NaN fails both comparisons
    return std::ranges::all_of(
      values, [](double cost) { return cost >= 0 && cost <= std::numeric_limits<double>::max(); });
  }

}// namespace detail

}// namespace fluxion

#endif

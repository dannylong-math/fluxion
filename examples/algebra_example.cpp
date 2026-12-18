// Changes the form of formulas on request: multiplies out a product, applies
// sin^2 + cos^2 = 1, takes an enthalpy relative to a reference temperature, and
// keeps the formula of a rounding error, which the algebra of real numbers
// would cancel to 0.

#include <fluxion/algebra.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/functions.hpp>
#include <fluxion/print.hpp>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::Expr;

// Multiplied out, the squares cancel
constexpr auto difference = fluxion::function([](Expr x) { return expand((x + 1) * (x - 1) - x * x); });

constexpr auto one = fluxion::function([](Expr angle) { return simplify(pow(sin(angle), 2) + pow(cos(angle), 2)); });

// The enthalpy of a gas with a heat capacity of a + 2 b T, relative to that at 298.15 K
constexpr double reference_temperature = 298.15;
constexpr double heat_a = 29.0;// J/(mol K)
constexpr double heat_b = 0.002;// J/(mol K^2)
constexpr auto enthalpy = fluxion::function([](Expr temperature) {
  const Expr absolute = heat_a * temperature + heat_b * temperature * temperature;
  return absolute - substitute(absolute, temperature, reference_temperature);
});

// The rounding error of a + b, exact for |a| >= |b| (Fast2Sum). Without the
// barriers, Fluxion simplifies the formula to 0.
constexpr auto rounding_error =
  fluxion::function([](Expr large, Expr small) { return small - barrier(barrier(large + small) - large); });

constexpr auto cancelled = fluxion::function([](Expr large, Expr small) { return small - ((large + small) - large); });

// The same enthalpy, written in plain C++ to check the result
double heat(double temperature) { return (heat_a * temperature) + (heat_b * temperature * temperature); }

}// namespace

int main()
{
  constexpr double temperature = 400.0;
  constexpr double large = 1.0;
  constexpr double small = 1.0e-20;

  try {
    std::println("expand:     {}", to_string(difference, "x"));// -1
    std::println("simplify:   {}", to_string(one, "angle"));// 1
    std::println("substitute: {}", to_string(enthalpy, "T"));
    std::println("barrier:    {}", to_string(rounding_error, "a", "b"));
    std::println("no barrier: {}", to_string(cancelled, "a", "b"));// 0

    const double relative = enthalpy(temperature);
    const double expected = heat(temperature) - heat(reference_temperature);
    std::println("h(400 K) - h(298.15 K) = {} J/mol", relative);
    std::println(
      "rounding error of 1 + 1e-20: {}, without barriers: {}", rounding_error(large, small), cancelled(large, small));

    constexpr double tolerance = 1.0e-9;
    const bool correct = difference(3.0) == -1.0 && one(0.7) == 1.0 && std::abs(relative - expected) < tolerance
                         && rounding_error(large, small) == small;
    return correct ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// out of memory, or the output could not be written
  }
}

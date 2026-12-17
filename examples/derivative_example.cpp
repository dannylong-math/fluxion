// Differentiates the van der Waals equation and checks its critical point,
// where the first two derivatives of the pressure by the volume are 0.

#include <fluxion/derivative.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::diff;
using fluxion::Expr;

// In reduced units the critical point is at temperature 1 and volume 1, where the pressure is 1
constexpr auto pressure = fluxion::function([](Expr temperature, Expr volume) {
  const Expr repulsion = 8 * temperature / (3 * volume - 1);
  return repulsion - 3 / (volume * volume);
});

constexpr auto slope =
  fluxion::function([](Expr temperature, Expr volume) { return diff(pressure(temperature, volume), volume); });

constexpr auto curvature = fluxion::function([](Expr temperature, Expr volume) {
  const Expr first = diff(pressure(temperature, volume), volume);
  return diff(first, volume);
});

// A derivative composes like any other function: this is the slope at volume 1/density
constexpr auto slope_at_density =
  fluxion::function([](Expr temperature, Expr density) { return slope(temperature, 1 / density); });

}// namespace

int main()
{
  try {
    const double first = slope(1.0, 1.0);
    const double second = curvature(1.0, 1.0);
    std::println("p = {}, dp/dv = {}, d2p/dv2 = {}", pressure(1.0, 1.0), first, second);
    constexpr double density = 0.5;
    std::println("dp/dv at T = 1, density = 0.5: {}", slope_at_density(1.0, density));

    constexpr double tolerance = 1.0e-12;
    const bool critical = std::abs(first) < tolerance && std::abs(second) < tolerance;
    return critical ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
}

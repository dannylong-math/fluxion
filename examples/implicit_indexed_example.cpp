// Solves the equation of state of a van der Waals fluid at three pressures in
// one formula, through an index, and checks the sum of the three volumes
// against the exact value.

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/implicit.hpp>
#include <fluxion/indexed.hpp>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::Expr;
using fluxion::Index;
using fluxion::Table;

// In reduced units, where the critical point is at temperature 1, volume 1 and pressure 1
constexpr auto pressure = fluxion::function([](Expr temperature, Expr volume) {
  const Expr repulsion = 8 * temperature / (3 * volume - 1);
  return repulsion - 3 / (volume * volume);
});

// Zero where the fluid has the pressure `target`
constexpr auto pressure_balance =
  fluxion::function([](Expr volume, Expr temperature, Expr target) { return pressure(temperature, volume) - target; });

// Three pressures, at which the volumes at temperature 2 are 1, 2 and 3
constexpr Table<3> pressures{ 5.0, 2.45, 5.0 / 3 };

// An argument with an index gives one solution for each value of the index: here
// three equations of one unknown each, solved one by one, and not a system of
// three. Each one stops on its own; one that fails is NaN, and so is the sum.
constexpr auto total_volume = fluxion::function([](Expr temperature, Index state) {
  const Expr ideal_gas = 8 * temperature / (3 * pressures(state));
  return sum(state, fluxion::implicit(pressure_balance, ideal_gas, temperature, pressures(state)));
});

}// namespace

int main()
{
  // At temperature 2 the three volumes are 1, 2 and 3
  constexpr double temperature = 2.0;
  constexpr double exact = 6.0;
  constexpr double tolerance = 1.0e-12;

  try {
    const double three_volumes = total_volume(temperature);
    if (std::isnan(three_volumes)) {
      std::println("Newton's method did not converge for at least one pressure");
      return EXIT_FAILURE;
    }
    std::println("the volumes at three pressures add up to {}", three_volumes);
    return std::abs(three_volumes - exact) <= tolerance * exact ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
}

// Finds the volume of a van der Waals fluid from its temperature and pressure,
// by solving the equation of state, and checks the volume and its derivatives
// against the exact values. Then solves the equation for several pressures at
// once, through an index.

#include <fluxion/derivative.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/implicit.hpp>
#include <fluxion/indexed.hpp>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::diff;
using fluxion::Expr;
using fluxion::Index;
using fluxion::Table;

// In reduced units, where the critical point is at temperature 1, volume 1 and pressure 1
constexpr auto pressure = fluxion::function([](Expr temperature, Expr volume) {
  const Expr repulsion = 8 * temperature / (3 * volume - 1);
  return repulsion - 3 / (volume * volume);
});

// Zero where the fluid has the pressure `target`. The unknown comes first, the
// parameters of the equation after it.
constexpr auto pressure_balance =
  fluxion::function([](Expr volume, Expr temperature, Expr target) { return pressure(temperature, volume) - target; });

// Above the critical temperature there is one volume for each pressure, and
// Newton's method finds it quickly from the volume of the ideal gas
constexpr fluxion::SolverOptions newton{ .iterations = 20 };

// Lambdas cannot capture, so the parameters are passed on to the residual
constexpr auto volume = fluxion::function([](Expr temperature, Expr target) {
  const Expr ideal_gas = 8 * temperature / (3 * target);
  return fluxion::implicit<newton>(pressure_balance, ideal_gas, temperature, target);
});

// The derivatives come from the implicit function theorem: dv/dp = 1 / (dp/dv)
constexpr auto volume_by_pressure =
  fluxion::function([](Expr temperature, Expr target) { return diff(volume(temperature, target), target); });

constexpr auto volume_by_temperature =
  fluxion::function([](Expr temperature, Expr target) { return diff(volume(temperature, target), temperature); });

constexpr auto volume_curvature = fluxion::function([](Expr temperature, Expr target) {
  const Expr slope = diff(volume(temperature, target), target);
  return diff(slope, target);
});

// Three pressures, at which the volumes at temperature 2 are 1, 2 and 3
constexpr Table<3> pressures{ 5.0, 2.45, 5.0 / 3 };

// An argument with an index gives one solution for each value of the index: here
// three equations of one unknown each, solved one by one, and not a system of three
constexpr auto total_volume = fluxion::function([](Expr temperature, Index state) {
  const Expr ideal_gas = 8 * temperature / (3 * pressures(state));
  return sum(state, fluxion::implicit<newton>(pressure_balance, ideal_gas, temperature, pressures(state)));
});

[[nodiscard]] bool close(double value, double exact)
{
  constexpr double tolerance = 1.0e-12;
  return std::abs(value - exact) <= tolerance * std::abs(exact);
}

}// namespace

int main()
{
  // At temperature 2 and pressure 5 the volume is 1
  constexpr double temperature = 2.0;
  constexpr double target = 5.0;

  try {
    const double molar_volume = volume(temperature, target);
    if (std::isnan(molar_volume)) {
      std::println("Newton's method did not converge");
      return EXIT_FAILURE;
    }
    const double dv_dp = volume_by_pressure(temperature, target);
    const double dv_dt = volume_by_temperature(temperature, target);
    const double d2v_dp2 = volume_curvature(temperature, target);
    const double three_volumes = total_volume(temperature);
    std::println("v = {}, dv/dp = {}, dv/dT = {}, d2v/dp2 = {}", molar_volume, dv_dp, dv_dt, d2v_dp2);
    std::println("the volumes at three pressures add up to {}", three_volumes);

    const bool exact = close(molar_volume, 1.0) && close(dv_dp, -1.0 / 6) && close(dv_dt, 2.0 / 3)
                       && close(d2v_dp2, 1.0 / 12) && close(three_volumes, 6.0);
    return exact ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
}

// The alpha function of the Peng-Robinson equation for methane, which changes
// form at the critical temperature: Soave's form below it, and above it the one
// of Boston and Mathias, which stays positive however hot it gets.

#include <fluxion/derivative.hpp>
#include <fluxion/domain.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/functions.hpp>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::Expr;

constexpr double critical_temperature = 190.56;// K
constexpr double acentric_factor = 0.011;
constexpr double slope = 0.37464 + (1.54226 * acentric_factor) - (0.26992 * acentric_factor * acentric_factor);

// Chosen so that alpha and its derivative are continuous at the critical temperature
constexpr double power = 1 + (slope / 2);
constexpr double decay = 1 - (1 / power);

// Both forms are computed and one is chosen, without a branch at run time. A
// comparison gives a condition, not a bool, so `if (reduced > 1)` would not compile.
constexpr auto alpha = fluxion::function([](Expr temperature) {
  assume(temperature > 0);
  const Expr reduced = temperature / critical_temperature;
  const Expr soave = pow(1 + slope * (1 - sqrt(reduced)), 2);
  const Expr boston_mathias = exp(2 * decay * (1 - pow(reduced, power)));
  return select(reduced > 1, boston_mathias, soave);
});

// The derivative is taken branch by branch. At the critical temperature itself
// the condition is false, so the slope there is the one of Soave's form.
constexpr auto alpha_slope = fluxion::function([](Expr temperature) { return diff(alpha(temperature), temperature); });

}// namespace

int main()
{
  try {
    for (const double temperature : { 150.0, critical_temperature, 250.0, 400.0 }) {
      std::println(
        "T = {} K: alpha = {}, d alpha/dT = {} 1/K", temperature, alpha(temperature), alpha_slope(temperature));
    }
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }

  // Just above the critical temperature, the other form gives the same value and slope
  constexpr double above = critical_temperature * (1 + 1.0e-9);
  constexpr double tolerance = 1.0e-6;
  const bool continuous = std::abs(alpha(above) - alpha(critical_temperature)) < tolerance
                          && std::abs(alpha_slope(above) - alpha_slope(critical_temperature))
                               < tolerance * std::abs(alpha_slope(critical_temperature));
  return continuous ? EXIT_SUCCESS : EXIT_FAILURE;
}

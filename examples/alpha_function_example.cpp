// The alpha function of the Peng-Robinson equation for methane, which changes
// form at the critical temperature: Soave's form below it, and above it the one
// of Boston and Mathias, which stays positive however hot it gets.

#include <fluxion/derivative.hpp>
#include <fluxion/domain.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/functions.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::Expr;

constexpr double critical_temperature = 190.56;// K
constexpr double supercritical_temperature = 400.0;// K, where only Boston and Mathias's form applies
constexpr double acentric_factor = 0.011;
constexpr double slope = 0.37464 + (1.54226 * acentric_factor) - (0.26992 * acentric_factor * acentric_factor);

// Chosen so that alpha and its derivative are continuous at the critical temperature
constexpr double power = 1 + (slope / 2);
constexpr double decay = 1 - (1 / power);

// Each form is meant for its side of the critical temperature, and says so
constexpr auto soave = fluxion::function([](Expr temperature) {
  assume(temperature > 0);
  assume(temperature <= critical_temperature);
  return pow(1 + slope * (1 - sqrt(temperature / critical_temperature)), 2);
});

constexpr auto boston_mathias = fluxion::function([](Expr temperature) {
  assume(temperature > critical_temperature);
  return exp(2 * decay * (1 - pow(temperature / critical_temperature, power)));
});

// Both forms are computed and one is chosen, without a branch at run time. A
// comparison gives a condition, not a bool, so `if (temperature > critical_temperature)`
// would not compile. The facts of each form apply only where it is chosen, so
// they do not contradict each other.
constexpr auto alpha = fluxion::function([](Expr temperature) {
  return select(temperature > critical_temperature, boston_mathias(temperature), soave(temperature));
});

// The derivative is taken branch by branch. At the critical temperature itself
// the condition is false, so the slope there is the one of Soave's form.
constexpr auto alpha_slope = fluxion::function([](Expr temperature) { return diff(alpha(temperature), temperature); });

// Code written once for numbers and for expressions uses the usual `using std::max;`:
// for two expressions, the unqualified call chooses Fluxion's `max`, and for two
// numbers `std::max`. Here, how far the temperature is above the critical one,
// relative to it, and 0 below it.
template<class Real> [[nodiscard]] constexpr Real supercritical_excess(Real temperature)
{
  using std::max;
  return max((temperature / critical_temperature) - Real{ 1 }, Real{ 0 });
}

constexpr auto excess = fluxion::function([](Expr temperature) { return supercritical_excess(temperature); });

}// namespace

int main()
{
  // A negative temperature chooses Soave's form, and is outside its domain
  if (!alpha.in_domain(supercritical_temperature) || alpha.in_domain(-1.0)
      || soave.in_domain(supercritical_temperature)) {
    return EXIT_FAILURE;
  }

  try {
    for (const double temperature : { 150.0, critical_temperature, 250.0, supercritical_temperature }) {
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
  // The same code gives the same numbers, as a formula and by hand
  const bool same_excess =
    std::abs(excess(supercritical_temperature) - supercritical_excess(supercritical_temperature)) < tolerance
    && std::abs(excess(critical_temperature / 2)) < tolerance;
  return continuous && same_excess ? EXIT_SUCCESS : EXIT_FAILURE;
}

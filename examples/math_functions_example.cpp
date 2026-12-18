// The Gibbs energy of mixing two liquids, and a damped oscillation: formulas
// that need more than + - * /.

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/functions.hpp>

#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::Expr;

// Regular solution, in units of R, with an interaction that fades with temperature.
// Math functions need no `using`: they are found by the type of their argument.
constexpr auto mixing_energy = fluxion::function([](Expr temperature, Expr x) {
  const Expr interaction = 800 * pow(temperature / 300, -0.5);
  return temperature * (xlogx(x) + xlogx(1 - x)) + interaction * x * (1 - x);
});

constexpr auto oscillation = fluxion::function(
  [](Expr time, Expr damping) { return exp(-damping * time) * cos(sqrt(1 - pow(damping, 2)) * time); });

}// namespace

int main()
{
  constexpr double temperature = 350.0;
  constexpr double time = 2.0;
  constexpr double damping = 0.1;

  try {
    // xlogx(0) is 0, so the pure liquids need no special case
    for (const double fraction : { 0.0, 0.25, 0.5, 0.75, 1.0 }) {
      std::println("g({}) = {} K", fraction, mixing_energy(temperature, fraction));
    }
    std::println("displacement = {}", oscillation(time, damping));
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
  return EXIT_SUCCESS;
}

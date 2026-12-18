// Sets options for all functions of a project, and other ones for a single function.

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/functions.hpp>
#include <fluxion/options.hpp>

#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::Expr;

// A project declares its options once, in a header of its own. This one uses
// a math library whose exp and log are fast, and runs on threads with a small
// stack. All other options keep their defaults.
constexpr fluxion::Options project_options{
  .costs = { .exp = 8, .log = 8 },
  .scratch_limit = 4096,
};

// The rate constant of a reaction, with the activation temperature in kelvin
constexpr auto rate_constant = fluxion::function<project_options>([](Expr temperature, Expr factor, Expr activation) {
  return factor * pow(temperature, Expr{ 3 } / 2) * exp(-activation / temperature);
});

// One function can differ: it starts from the options of the project
constexpr fluxion::Options large_options = [] {
  fluxion::Options options = project_options;
  options.scratch_limit *= 4;
  return options;
}();

// The options of the function that is called apply, also to the formula of `rate_constant` in it
constexpr auto equilibrium_constant =
  fluxion::function<large_options>([](Expr temperature, Expr forward_activation, Expr backward_activation) {
    return rate_constant(temperature, 1, forward_activation) / rate_constant(temperature, 1, backward_activation);
  });

}// namespace

int main()
{
  constexpr double temperature = 1000.0;
  constexpr double factor = 2.0e4;
  constexpr double forward_activation = 8000.0;
  constexpr double backward_activation = 9000.0;

  try {
    std::println("k = {}", rate_constant(temperature, factor, forward_activation));
    std::println("K = {}", equilibrium_constant(temperature, forward_activation, backward_activation));
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
  return EXIT_SUCCESS;
}

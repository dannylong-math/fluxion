// Prints the formula behind a function, as Fluxion simplified it.

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/print.hpp>

#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::Expr;

constexpr auto kinetic_energy = fluxion::function([](Expr mass, Expr speed) { return mass * speed * speed / 2; });

// The energy of two equal masses
constexpr auto pair_energy =
  fluxion::function([](Expr mass, Expr speed) { return kinetic_energy(mass, speed) + kinetic_energy(mass, speed); });

}// namespace

int main()
{
  try {
    std::println("one mass:   {}", to_string(kinetic_energy, "m", "v"));
    std::println("two masses: {}", to_string(pair_energy, "m", "v"));// m*v^2
    std::println("unnamed:    {}", to_string(pair_energy));// x0*x1^2
  } catch (const std::exception &) {
    return EXIT_FAILURE;// out of memory, or the output could not be written
  }
  return EXIT_SUCCESS;
}

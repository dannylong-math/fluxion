// Computes the vapor pressure of water for several temperatures at once, with
// the exp of a vector math library (see vector_math.hpp).

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/functions.hpp>

#include <array>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <print>
#include <span>

#include "vector_math.hpp"

namespace {

using fluxion::Expr;

// Antoine equation, in kPa and degrees Celsius
constexpr double offset = 16.3872;
constexpr double slope = 3885.70;
constexpr double shift = 230.170;

constexpr auto vapor_pressure =
  fluxion::function([](Expr temperature) { return exp(offset - slope / (temperature + shift)); });

}// namespace

int main()
{
  constexpr std::size_t cells = 8 * Lanes::size();
  constexpr double coldest = 10.0;
  std::array<double, cells> pressure{};

  // Each call computes as many cells as there are lanes, 1 degree apart
  for (std::size_t cell = 0; cell < cells; cell += Lanes::size()) {
    const Lanes temperature{ [cell](std::size_t lane) { return coldest + static_cast<double>(cell + lane); } };
    store(vapor_pressure(temperature), std::span{ pressure }.subspan(cell).first<Lanes::size()>());
  }

  try {
    std::println("{}", pressure);
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
  return EXIT_SUCCESS;
}

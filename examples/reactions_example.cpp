// Arrhenius rates of a small reaction mechanism, and the production of each
// species from sparse tables of coefficients.

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/functions.hpp>
#include <fluxion/indexed.hpp>

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::Expr;
using fluxion::Index;
using fluxion::Table;
using fluxion::Vec;

constexpr std::size_t species_count = 4;
constexpr std::size_t reaction_count = 3;

// H2 + I2 -> 2 HI, 2 HI -> H2 + I2 and I2 -> 2 I. The species are H2, I2, HI and I.
constexpr Table<species_count, reaction_count> consumed{
  { 1, 0, 0 },
  { 1, 0, 1 },
  { 0, 2, 0 },
  { 0, 0, 0 },
};
constexpr Table<species_count, reaction_count> formed{
  { 0, 1, 0 },
  { 0, 1, 0 },
  { 2, 0, 0 },
  { 0, 0, 2 },
};
constexpr Table<species_count> molar_mass{ 2.016, 253.808, 127.912, 126.904 };

// A table can be computed from others
constexpr Table<species_count, reaction_count> net{ [](std::size_t species, std::size_t reaction) {
  return formed(species, reaction) - consumed(species, reaction);
} };

constexpr Table<reaction_count> factor{ 1.0e5, 6.0e4, 1.0e8 };
constexpr Table<reaction_count> exponent{ 0.5, 0.5, 0.0 };
constexpr Table<reaction_count> activation{ 20000.0, 22000.0, 18000.0 };// in kelvin

// The plain Arrhenius form, as a vector with one component for each reaction
constexpr auto rate_constants = fluxion::function([](Expr temperature, Index reaction) {
  return fluxion::vec<reaction_count>(
    reaction, factor(reaction) * pow(temperature, exponent(reaction)) * exp(-activation(reaction) / temperature));
});

// `unroll` writes one term for each entry of a table, so those with a 0 disappear
constexpr auto production = fluxion::function(
  [](Expr temperature, Vec<species_count> concentration, Index species, Index reaction, Index reactant) {
    const Expr reactants = prod(unroll(reactant), pow(concentration(reactant), consumed(reactant, reaction)));
    const Expr rate = rate_constants(temperature)(reaction) * reactants;
    return fluxion::vec<species_count>(unroll(species), sum(unroll(reaction), net(species, reaction) * rate));
  });

constexpr Table<species_count> start{ 1.0, 2.0, 0.5, 0.0 };
constexpr auto iodine_production =
  fluxion::function([](Expr temperature) { return production(temperature, start)(3); });
constexpr auto mass_production =
  fluxion::function([](Expr temperature) { return dot(molar_mass, production(temperature, start)); });

}// namespace

int main()
{
  constexpr double temperature = 1000.0;

  try {
    const double iodine = iodine_production(temperature);
    std::println("iodine atoms: {} mol/(m^3 s)", iodine);

    // Only the third reaction forms them, 2 for each I2. Reactions do not change the mass.
    const double expected = 2 * factor(2) * std::exp(-activation(2) / temperature) * start(1);
    constexpr double tolerance = 1.0e-9;
    const bool correct = std::abs(iodine - expected) < tolerance * expected
                         && std::abs(mass_production(temperature)) < tolerance * expected;
    return correct ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
}

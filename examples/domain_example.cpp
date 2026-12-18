// The Gibbs energy of an ideal gas mixture: a formula that holds only for a
// positive temperature and for mole fractions.

#include <fluxion/domain.hpp>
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

constexpr std::size_t components = 3;
constexpr double gas_constant = 8.314462618;
constexpr double reference_pressure = 1.0e5;
constexpr double pressure = 2.0e5;

// Gibbs energy of formation of methane, ethane and carbon dioxide at 298.15 K, in J/mol
constexpr Table<components> formation{ -50460.0, -31940.0, -394360.0 };

// The facts hold for the whole formula, wherever they are stated. `assume` and
// `simplex` need no `using`: they are found by the type of their argument.
constexpr auto gibbs = fluxion::function([](Expr temperature, Vec<components> x, Index species) {
  assume(temperature > 0);
  assume(simplex(x));// x(i) >= 0 for every i, and sum(x) == 1

  // With sum(x) == 1, the pressure term needs no sum over the components
  const Expr thermal = gas_constant * temperature;
  return sum(species, x(species) * (formation(species) + thermal * log(Expr{ pressure } / reference_pressure)))
         + thermal * sum(species, xlogx(x(species)));
});

// The facts about x become facts about the feed, which are checked while
// compiling: a negative fraction, or fractions that do not add up to 1, would
// not compile.
constexpr Table<components> feed{ 0.5, 0.3, 0.2 };
constexpr auto feed_gibbs = fluxion::function([](Expr temperature) { return gibbs(temperature, feed); });

double gibbs_by_hand(double temperature)
{
  double total = gas_constant * temperature * std::log(pressure / reference_pressure);
  for (std::size_t species = 0; species < components; ++species) {
    const double fraction = feed(species);
    total += fraction * (formation(species) + (gas_constant * temperature * std::log(fraction)));
  }
  return total;
}

}// namespace

int main()
{
  constexpr double temperature = 300.0;

  // A call does not check its arguments: outside the domain its result is
  // unspecified. `in_domain` checks them, for tests and debug builds.
  if (!feed_gibbs.in_domain(temperature) || feed_gibbs.in_domain(-temperature)) { return EXIT_FAILURE; }

  try {
    const double result = feed_gibbs(temperature);
    std::println("g = {} J/mol", result);

    constexpr double tolerance = 1.0e-12;
    const double expected = gibbs_by_hand(temperature);
    return std::abs(result - expected) < tolerance * std::abs(expected) ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
}

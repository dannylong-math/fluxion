// Computes the density of air at many temperatures in parallel. A function is an
// ordinary callable, so a standard algorithm runs it with any execution policy,
// one call per point. The molar mass comes from tables, which take a policy too.
// With libstdc++ and TBB's headers installed, the program must link TBB::tbb.

#include <fluxion/execution.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/indexed.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <execution>
#include <print>
#include <ranges>
#include <vector>

namespace {

using fluxion::Expr;
using fluxion::Table;

constexpr double gas_constant = 8.314462618;// J/(mol K)
constexpr double pressure = 101325.0;// Pa

// A simple air: mole fractions and molar masses in g/mol of nitrogen and oxygen
constexpr Table<2> fraction{ 0.75, 0.25 };
constexpr Table<2> molar_mass{ 28.0, 32.0 };

// A policy has no effect while compiling, so this is a constant
constexpr double air_molar_mass = fluxion::dot(std::execution::par, fraction, molar_mass) / 1000.0;// kg/mol
static_assert(fluxion::sum(std::execution::par, fraction) == 1.0);

constexpr auto density =
  fluxion::function([](Expr temperature) { return pressure * air_molar_mass / (gas_constant * temperature); });

}// namespace

int main()
{
  constexpr std::size_t points = 10000;
  constexpr double coldest = 200.0;// K
  constexpr double step = 0.01;// K

  try {
    std::vector<double> temperature(points);
    std::ranges::transform(std::views::iota(std::size_t{ 0 }, points), temperature.begin(), [](std::size_t point) {
      return coldest + (step * static_cast<double>(point));
    });

    // One call per temperature, spread over threads. A call allocates nothing and
    // takes no lock, so the calls may also be interleaved on one thread.
    std::vector<double> result(points);
    std::transform(std::execution::par_unseq, temperature.begin(), temperature.end(), result.begin(), density);

    // At run time the policy decides how the table is added up
    const double molar_mass_now = fluxion::dot(std::execution::unseq, fraction, molar_mass) / 1000.0;

    std::println("rho({} K) = {} kg/m^3, rho({} K) = {} kg/m^3",
      temperature.front(),
      result.front(),
      temperature.back(),
      result.back());

    const double expected = pressure * molar_mass_now / (gas_constant * temperature.back());
    constexpr double tolerance = 1.0e-12;
    return std::abs(result.back() - expected) < tolerance * expected ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// out of memory, or the output could not be written
  }
}

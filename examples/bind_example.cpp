// Heat capacities that are known only at run time, as if read from a file. A
// class binds them once; its calls then compute only what depends on the state.
// The bound numbers mix with those of a call as if all were passed together, so
// the same bound function also computes several temperatures at once with SIMD.

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/indexed.hpp>
#include <fluxion/views.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <print>
#include <span>
#include <vector>

#include "vector_math.hpp"

namespace {

using fluxion::Expr;
using fluxion::Index;
using fluxion::Vec;

constexpr std::size_t components = 3;
constexpr double reference_temperature = 298.15;

// Run-time parameters are ordinary arguments, listed first
constexpr auto mixture_enthalpy =
  fluxion::function([](Vec<components> heat_capacity, Expr temperature, Vec<components> amount, Index species) {
    return sum(species, amount(species) * heat_capacity(species)) * (temperature - reference_temperature);
  });

class Mixture
{
public:
  // The bound function holds copies of the values that it needs, so the data may go away
  explicit Mixture(std::span<const double, components> heat_capacity)
    : enthalpy_{ mixture_enthalpy.bind(heat_capacity) }
  {}

  [[nodiscard]] double enthalpy(double temperature, std::span<const double, components> amount) const
  { return enthalpy_(temperature, amount); }

private:
  fluxion::Bound<decltype(mixture_enthalpy), std::span<const double, components>> enthalpy_;
};

// Stands in for a file: heat capacities of N2, O2 and CO2, in J/(mol K)
constexpr std::array<double, components> file_contents{ 29.12, 29.38, 37.13 };

std::vector<double> read_heat_capacities() { return { file_contents.begin(), file_contents.end() }; }

}// namespace

int main()
{
  constexpr double temperature = 350.0;
  const std::array<double, components> amount{ 0.78, 0.21, 0.01 };

  try {
    const std::vector<double> heat_capacity = read_heat_capacities();
    const Mixture air{ fluxion::view<components>(heat_capacity) };
    const double enthalpy = air.enthalpy(temperature, amount);

    // Any number of leading arguments can be bound, here also the temperature
    const auto at_temperature = mixture_enthalpy.bind(fluxion::view<components>(heat_capacity), temperature);
    std::println("H = {} J, the same at fixed T: {} J", enthalpy, at_temperature(amount));

    // Bound as double, called with one temperature per lane: computes in the SIMD type
    const auto with_heat_capacity = mixture_enthalpy.bind(fluxion::view<components>(heat_capacity));
    const Lanes temperatures{ [](std::size_t lane) { return temperature + static_cast<double>(lane); } };
    const Lanes enthalpies = with_heat_capacity(temperatures, amount);
    std::array<double, Lanes::size()> lanes{};
    store(enthalpies, lanes);
    std::println("{} temperatures at once, H at T: {} J", Lanes::size(), lanes.at(0));

    double expected = 0.0;
    for (std::size_t species = 0; species < components; ++species) {
      expected += amount.at(species) * heat_capacity.at(species) * (temperature - reference_temperature);
    }
    constexpr double tolerance = 1.0e-12;
    const bool correct =
      std::abs(enthalpy - expected) < tolerance * expected && std::abs(lanes.at(0) - expected) < tolerance * expected;
    return correct ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the size did not match, or the output could not be written
  }
}

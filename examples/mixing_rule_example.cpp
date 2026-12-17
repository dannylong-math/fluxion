// Mixes the parameters of three components with a double sum, and compares
// the result with the same sums written as loops.

#include <fluxion/function.hpp>
#include <fluxion/indexed.hpp>

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <print>

#include "mixture.hpp"

namespace {

using mixture::components;
using mixture::feed;
using mixture::feed_attraction;

constexpr fluxion::Table<components> covolume{ 4.278e-5, 6.380e-5, 4.267e-5 };

// A sum over nothing but tables is a number
constexpr double feed_covolume = dot(feed, covolume);

double pure(double temperature, std::size_t species)
{ return mixture::critical_attraction(species) * std::exp(1 - (temperature / mixture::critical_temperature(species))); }

double attraction_with_loops(double temperature)
{
  double total = 0.0;
  for (std::size_t row = 0; row < components; ++row) {
    for (std::size_t column = 0; column < components; ++column) {
      const double pair = std::sqrt(pure(temperature, row) * pure(temperature, column));
      total += feed(row) * feed(column) * (1 - mixture::interaction(row, column)) * pair;
    }
  }
  return total;
}

}// namespace

int main()
{
  constexpr double temperature = 300.0;

  try {
    const double result = feed_attraction(temperature);
    std::println("a = {} Pa m^6/mol^2, b = {} m^3/mol", result, feed_covolume);

    constexpr double tolerance = 1.0e-12;
    return std::abs(result - attraction_with_loops(temperature)) < tolerance ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
}

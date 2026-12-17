// Second derivatives of the attraction parameter of a mixture: single entries,
// and the curvature along a change of the composition.

#include <fluxion/derivative.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/indexed.hpp>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <print>

#include "mixture.hpp"

namespace {

using fluxion::Expr;
using fluxion::Index;
using fluxion::Vec;
using mixture::components;
using mixture::feed;
using mixture::feed_attraction;

// A function may return a matrix
constexpr auto curvature = fluxion::function(
  [](Expr temperature, Vec<components> x) { return hessian(mixture::attraction(temperature, x), x); });

constexpr auto methane_ethane = fluxion::function([](Expr temperature) { return curvature(temperature, feed)(0, 1); });

// Matrix products are written with indices
constexpr auto curvature_along_feed = fluxion::function([](Expr temperature, Index row, Index column) {
  return sum(row, column, feed(row) * curvature(temperature, feed)(row, column) * feed(column));
});

}// namespace

int main()
{
  constexpr double temperature = 300.0;

  try {
    std::println("d2a/dx0dx1 = {}", methane_ethane(temperature));

    // The attraction is quadratic in x, so this is twice its value
    constexpr double tolerance = 1.0e-12;
    const double difference = curvature_along_feed(temperature) - (2 * feed_attraction(temperature));
    return std::abs(difference) < tolerance ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
}

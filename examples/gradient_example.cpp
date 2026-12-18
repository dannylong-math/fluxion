// Differentiates the attraction parameter of a mixture by the amount of each
// component, and checks Euler's theorem for the derivatives.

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
using fluxion::Vec;
using mixture::components;
using mixture::feed;
using mixture::feed_attraction;

// A function may return a vector
constexpr auto partial_attraction = fluxion::function(
  [](Expr temperature, Vec<components> x) { return gradient(mixture::attraction(temperature, x), x); });

// The derivatives are taken before the feed is inserted
constexpr auto methane_in_feed =
  fluxion::function([](Expr temperature) { return partial_attraction(temperature, feed)(0); });

constexpr auto weighted_sum =
  fluxion::function([](Expr temperature) { return dot(feed, partial_attraction(temperature, feed)); });

}// namespace

int main()
{
  constexpr double temperature = 300.0;

  try {
    std::println("da/dx for methane = {}", methane_in_feed(temperature));

    // The attraction is quadratic in x, so the weighted sum of its derivatives is twice its value
    constexpr double tolerance = 1.0e-12;
    const double difference = weighted_sum(temperature) - (2 * feed_attraction(temperature));
    return std::abs(difference) < tolerance ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
}

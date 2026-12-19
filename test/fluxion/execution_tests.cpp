#include <boost/ut.hpp>

#include <fluxion/execution.hpp>
#include <fluxion/indexed.hpp>

#include <cstddef>
#include <execution>

namespace {
using namespace boost::ut;
using fluxion::Table;

// Halves add up exactly in any order, so every policy gives the same sum
constexpr std::size_t halves_size = 1001;
constexpr double half = 0.5;
constexpr double halves_sum = 500.5;
constexpr double halves_dot = 250.25;
constexpr Table<halves_size> halves{ [](std::size_t) { return half; } };

const suite<"execution"> execution_suite = [] {
  tag("fn:fluxion::sum") / "every policy adds up a table at run time"_test = [] {
    expect(sum(std::execution::seq, halves) == halves_sum);
    expect(sum(std::execution::unseq, halves) == halves_sum);
    expect(sum(std::execution::par, halves) == halves_sum);
    expect(sum(std::execution::par_unseq, halves) == halves_sum);
  };

  tag("fn:fluxion::dot") / "every policy multiplies two tables at run time"_test = [] {
    expect(dot(std::execution::seq, halves, halves) == halves_dot);
    expect(dot(std::execution::unseq, halves, halves) == halves_dot);
    expect(dot(std::execution::par, halves, halves) == halves_dot);
    expect(dot(std::execution::par_unseq, halves, halves) == halves_dot);
  };
};
}// namespace

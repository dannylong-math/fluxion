// Expands the sum of squared deviations from the mean of three numbers into
// the textbook form sum(x^2) - sum(x)^2 / 3, which needs one pass over the
// data instead of two.

#include <fluxion/algebra.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/indexed.hpp>
#include <fluxion/print.hpp>

#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::Expr;
using fluxion::Index;
using fluxion::Vec;

constexpr auto deviations = fluxion::function([](Vec<3> x, Index each) {
  const Expr mean = sum(x) / 3;
  return expand(sum(each, (x(each) - mean) * (x(each) - mean)));
});

}// namespace

int main()
{
  try {
    std::println("{}", to_string(deviations, "x"));// sum(i, x(i)^2) - 1/3*sum(i, x(i))^2
  } catch (const std::exception &) {
    return EXIT_FAILURE;// out of memory, or the output could not be written
  }
  return EXIT_SUCCESS;
}

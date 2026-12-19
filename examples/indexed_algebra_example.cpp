// Expands the sum of squared deviations from the mean of three numbers into
// the textbook form sum(x^2) - sum(x)^2 / 3, and checks the text of the result.
//
// expand changes the formula that is computed, not only the text: lowering is
// not guaranteed to turn the result back into the form that was written. Here
// that matters for accuracy. The expanded form subtracts two large numbers when
// the deviations are small compared with the mean, and loses digits that the
// written form keeps, so compute a variance from the written form. The
// expanded form is shown here as what expand does, not as a better formula.

#include <fluxion/algebra.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/indexed.hpp>
#include <fluxion/print.hpp>

#include <cstdlib>
#include <exception>
#include <print>
#include <string>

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
    const std::string text = to_string(deviations, "x");
    std::println("{}", text);
    return text == "sum(i, x(i)^2) - 1/3*sum(i, x(i))^2" ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// out of memory, or the output could not be written
  }
}

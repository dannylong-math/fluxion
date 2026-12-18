// Second derivatives of the attraction parameter of a mixture as numbers:
// returned as an array of rows, and written into a column-major matrix as a
// linear algebra library holds it. Then that matrix and one of its rows are
// arguments of other functions.

#include <fluxion/derivative.hpp>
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

#include "dense.hpp"
#include "mixture.hpp"

namespace {

using fluxion::Expr;
using fluxion::Index;
using fluxion::Mat;
using fluxion::Vec;
using mixture::components;

using Square = std::array<std::array<double, components>, components>;
using ColumnMajor = fluxion::MatrixView<double, components, components, fluxion::column_major>;
using ConstColumnMajor = fluxion::MatrixView<const double, components, components, fluxion::column_major>;

constexpr auto curvature = fluxion::function(
  [](Expr temperature, Vec<components> x) { return hessian(mixture::attraction(temperature, x), x); });

constexpr auto quadratic_form =
  fluxion::function([](Mat<components, components> matrix, Vec<components> x, Index row, Index column) {
    return sum(row, column, x(row) * matrix(row, column) * x(column));
  });

constexpr auto weighted_sum =
  fluxion::function([](Vec<components> weights, Vec<components> x) { return dot(weights, x); });

}// namespace

int main()
{
  constexpr double temperature = 300.0;
  const std::array<double, components> amounts{ 0.7, 0.2, 0.1 };// the same as mixture::feed

  // Returned by value, row by row
  const Square rows = curvature(temperature, amounts);

  try {
    // Written into the caller's matrix, without a copy
    dense::Matrix<components, components> hessian{};
    curvature.into(temperature, amounts, ColumnMajor{ hessian.data() });

    // The same matrix as an argument
    const double form = quadratic_form(ConstColumnMajor{ hessian.data() }, amounts);

    // A row of a column-major matrix is not contiguous: its entries are a column apart
    const fluxion::StridedView<const double, components> first_row{ &hessian(0, 0),
      static_cast<std::size_t>(dense::Matrix<components, components>::outerStride()) };
    const double slope = weighted_sum(first_row, amounts);

    std::println("d2a/dx0dx1 = {}, da/dx0 = {}", rows.at(0).at(1), slope);

    // The attraction is quadratic in x, so x' H x is twice its value
    constexpr double tolerance = 1.0e-12;
    const bool correct =
      std::abs(form - (2 * mixture::feed_attraction(temperature))) < tolerance && rows.at(0).at(1) == hessian(0, 1);
    return correct ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the stride was 0, an entry was out of range, or the output could not be written
  }
}

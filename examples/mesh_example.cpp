// Computes several properties of an ideal gas in every cell of a mesh, with one
// call per cell, whose results go straight into the arrays of the mesh. The
// cells are independent, so a standard algorithm computes them in parallel.

#include <fluxion/views.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <execution>
#include <print>
#include <ranges>

#include "dense.hpp"
#include "ideal_gas.hpp"

int main()
{
  using Gas = ideal_gas::IdealGas<ideal_gas::Air>;
  using ideal_gas::Property;
  constexpr std::size_t components = Gas::size;
  constexpr std::size_t cells = 4;

  // The state of the mesh, held as with a linear algebra library: one column per cell
  const std::array<double, cells> temperature{ 280.0, 300.0, 320.0, 340.0 };
  const dense::Matrix<components, cells> concentration{ { 34.0, 9.0, 31.7, 8.4, 29.7, 7.9, 28.0, 7.4 } };

  try {
    // The results; a column of a column-major matrix is contiguous, so it is a view
    std::array<double, cells> pressure{};
    std::array<double, cells> enthalpy{};
    dense::Matrix<components, cells> potential{};

    // All properties that a cell needs in one call, which shares their work. Nothing is
    // allocated, and each cell writes only its own results, so the cells may run in
    // parallel. An exception here would end the program, but a column always has the
    // size of the view.
    const auto mesh = std::views::iota(std::size_t{ 0 }, cells);
    std::for_each(std::execution::par, mesh.begin(), mesh.end(), [&](std::size_t cell) {
      const auto column = static_cast<dense::Index>(cell);
      Gas::evaluate<Property::pressure, Property::chemical_potential, Property::enthalpy>(temperature.at(cell),
        fluxion::view<components>(concentration.col(column)),
        pressure.at(cell),
        fluxion::view<components>(potential.col(column)),
        enthalpy.at(cell));
    });

    std::println("p = {} Pa", pressure);
    std::println("h = {} J/mol", enthalpy);

    // The pressure of the last cell is c R T
    const double expected = (28.0 + 7.4) * ideal_gas::gas_constant * temperature.back();
    constexpr double tolerance = 1.0e-12;
    return std::abs(pressure.back() - expected) < tolerance * expected ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
}

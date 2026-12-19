// Properties of air from a class that hides Fluxion, called with the vector of
// a linear algebra library, and checked against the closed-form results of an
// ideal gas.

#include <fluxion/views.hpp>

#include <array>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <print>

#include "dense.hpp"
#include "ideal_gas.hpp"

int main()
{
  using Gas = ideal_gas::IdealGas<ideal_gas::Air>;
  using ideal_gas::Air;
  using ideal_gas::gas_constant;
  constexpr double temperature = 350.0;

  try {
    // Data that Fluxion does not know: view<N> needs only data() and size(), and checks the size
    const dense::Vector<Gas::size> concentration{ { 27.1, 7.2 } };// mol/m^3
    const double pressure = Gas::pressure(temperature, fluxion::view<Gas::size>(concentration));
    const double enthalpy = Gas::enthalpy(temperature, fluxion::view<Gas::size>(concentration));

    // A vector result is a std::array, in the caller's memory
    const std::array<double, Gas::size> potential =
      Gas::chemical_potential(temperature, fluxion::view<Gas::size>(concentration));
    std::println("p = {} Pa, h = {} J/mol, mu = {} J/mol", pressure, enthalpy, potential);

    // p = c R T, and h is the mole-weighted heat taken up since the reference temperature
    const double total = concentration(0) + concentration(1);
    const double heating = temperature - Air::reference_temperature;
    const double expected_enthalpy =
      ((concentration(0) * Air::heat_capacity(0)) + (concentration(1) * Air::heat_capacity(1))) * heating / total;
    constexpr double tolerance = 1.0e-12;
    const bool correct = std::abs(pressure - (total * gas_constant * temperature)) < tolerance * pressure
                         && std::abs(enthalpy - expected_enthalpy) < tolerance * expected_enthalpy;
    return correct ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// a size did not match, or the output could not be written
  }
}

// Writes the van der Waals equation once, evaluates it for several number
// types, and builds a second function from it.

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>

#include <complex>
#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::Expr;

// Carbon dioxide, in SI units
constexpr double gas_constant = 8.314462618;
constexpr double attraction = 0.3640;
constexpr double covolume = 4.267e-5;

constexpr double room_temperature = 298.15;

// Pressure from the temperature and the molar volume
constexpr auto pressure = fluxion::function([](Expr temperature, Expr volume) {
  return gas_constant * temperature / (volume - covolume) - attraction / (volume * volume);
});

// Called with symbols, `pressure` is part of a new formula
constexpr auto compressibility = fluxion::function(
  [](Expr temperature, Expr volume) { return pressure(temperature, volume) * volume / (gas_constant * temperature); });

// One argument may be a number, and any argument may be a formula
constexpr auto room_pressure = fluxion::function([](Expr density) { return pressure(room_temperature, 1 / density); });

}// namespace

int main()
{
  try {
    constexpr int temperature = 300;
    constexpr double volume = 1.0e-3;
    constexpr double density = 1 / volume;
    std::println("p(300, 1e-3) = {} Pa", pressure(temperature, volume));// an integer counts as the other type
    std::println("Z(300, 1e-3) = {}", compressibility(temperature, volume));
    std::println("p(298.15, 1e-3) = {} Pa", room_pressure(density));

    const float single = pressure(temperature, 1.0e-3F);// computed in float throughout
    std::println("in float: {} Pa", single);

    // The complex-step derivative dp/dT, without a symbolic derivative
    constexpr double step = 1.0e-30;
    const std::complex<double> shifted = pressure(std::complex<double>{ temperature, step }, volume);
    std::println("dp/dT = {} Pa/K", shifted.imag() / step);
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
  return EXIT_SUCCESS;
}

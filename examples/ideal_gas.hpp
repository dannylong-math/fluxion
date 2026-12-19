#ifndef IDEAL_GAS_HPP
#define IDEAL_GAS_HPP

// A class that computes the properties of an ideal gas mixture, all derived
// from one Helmholtz energy. Its callers see only numbers and views of their
// own data; Fluxion's types stay private.

#include <fluxion/derivative.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/functions.hpp>
#include <fluxion/indexed.hpp>

#include <array>
#include <cstddef>
#include <span>
#include <tuple>
#include <type_traits>
#include <utility>

namespace ideal_gas {

inline constexpr double gas_constant = 8.314462618;// J/(mol K)

enum class Property : unsigned char { pressure, enthalpy, entropy, chemical_potential };

// Compile-time data of a mixture of nitrogen and oxygen, in SI units
struct Air
{
  static constexpr std::size_t size = 2;
  static constexpr double reference_temperature = 298.15;
  static constexpr double reference_pressure = 1.0e5;
  static constexpr fluxion::Table<size> heat_capacity{ 29.12, 29.38 };
  static constexpr fluxion::Table<size> formation_enthalpy{ 0.0, 0.0 };
  static constexpr fluxion::Table<size> standard_entropy{ 191.61, 205.15 };
};

template<class Mixture> class IdealGas
{
public:
  static constexpr std::size_t size = Mixture::size;

  // Concentrations in mol/m^3. A std::array converts to it, other data through fluxion::view.
  template<class Number> using Concentrations = std::type_identity_t<std::span<const Number, size>>;

private:
  using Expr = fluxion::Expr;
  using Index = fluxion::Index;
  using Concentration = fluxion::Vec<size>;

  // The only physics: the standard Gibbs energy of each species, and the Helmholtz energy density
  static constexpr auto standard_gibbs = [](Expr temperature, Index species) {
    using M = Mixture;
    const Expr heating = temperature - M::reference_temperature;
    return M::formation_enthalpy(species) + (M::heat_capacity(species) * heating)
           - (temperature
              * (M::standard_entropy(species)
                 + (M::heat_capacity(species) * log(temperature / M::reference_temperature))));
  };

  static constexpr auto helmholtz = fluxion::function([](Expr temperature, Concentration concentration, Index species) {
    const Expr pressure_ratio = concentration(species) * gas_constant * temperature / Mixture::reference_pressure;
    return sum(species,
      concentration(species)
        * (standard_gibbs(temperature, species) + (gas_constant * temperature * (log(pressure_ratio) - 1))));
  });

  // Every property is derived from it, in one place
  template<Property P>
  static constexpr auto formula = [](Expr temperature, Concentration concentration) {
    const Expr energy = helmholtz(temperature, concentration);
    if constexpr (P == Property::pressure) {
      return dot(concentration, gradient(energy, concentration)) - energy;
    } else if constexpr (P == Property::chemical_potential) {
      return gradient(energy, concentration);
    } else if constexpr (P == Property::entropy) {
      return -diff(energy, temperature) / sum(concentration);// molar
    } else {
      const Expr heat = dot(concentration, gradient(energy, concentration)) - (temperature * diff(energy, temperature));
      return heat / sum(concentration);// molar
    }
  };

  // One shared program for each set of properties that is used
  template<Property... P>
  static constexpr auto program = fluxion::function([](Expr temperature, Concentration concentration) {
    return std::tuple{ formula<P>(temperature, concentration)... };
  });

public:
  template<class Number>
  [[nodiscard]] static constexpr Number pressure(Number temperature, Concentrations<Number> concentration)
  { return std::get<0>(program<Property::pressure>(temperature, concentration)); }

  template<class Number>
  [[nodiscard]] static constexpr Number enthalpy(Number temperature, Concentrations<Number> concentration)
  { return std::get<0>(program<Property::enthalpy>(temperature, concentration)); }

  template<class Number>
  [[nodiscard]] static constexpr std::array<Number, size> chemical_potential(Number temperature,
    Concentrations<Number> concentration)
  { return std::get<0>(program<Property::chemical_potential>(temperature, concentration)); }

  // Any set of properties at one state, written into the caller's memory in the same order
  template<Property... P, class Number, class... Out>
  static constexpr void evaluate(Number temperature, Concentrations<Number> concentration, Out &&...out)
  { program<P...>.into(temperature, concentration, std::forward<Out>(out)...); }
};

}// namespace ideal_gas

#endif

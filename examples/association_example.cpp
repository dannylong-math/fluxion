// Solves for the site fractions of an association term, as in the CPA and SAFT
// equations of state, for a mixture of water and methanol. Checks the chemical
// potentials, which Fluxion differentiates through the solution, against the
// short formula of Michelsen and Hendriks that holds at the solution.

#include <fluxion/derivative.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/functions.hpp>
#include <fluxion/implicit.hpp>
#include <fluxion/indexed.hpp>

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <print>

namespace {

using fluxion::Expr;
using fluxion::Index;
using fluxion::Table;
using fluxion::Vec;

constexpr std::size_t components = 2;// water and methanol
constexpr std::size_t sites = 4;// a donor and an acceptor on each molecule

constexpr double gas_constant = 8.314462618;

// How many sites of each kind a molecule has, by site and component
constexpr Table<sites, components> sites_per_molecule{
  { 1, 0 },
  { 1, 0 },
  { 0, 1 },
  { 0, 1 },
};

// Only a donor and an acceptor bond. Energies in kelvin, volumes in m^3/mol;
// the radial distribution function is left out to keep the example short.
constexpr Table<sites, sites> bond_energy{
  { 0, 2003, 0, 2480 },
  { 2003, 0, 2480, 0 },
  { 0, 2480, 0, 2958 },
  { 2480, 0, 2958, 0 },
};
constexpr Table<sites, sites> bond_volume{
  { 0, 1.0e-6, 0, 7.1e-7 },
  { 1.0e-6, 0, 7.1e-7, 0 },
  { 0, 7.1e-7, 0, 5.0e-7 },
  { 7.1e-7, 0, 5.0e-7, 0 },
};

// A liquid feed, in mol/m^3
constexpr Table<components> feed{ 30000.0, 10000.0 };

// Newton's method starts with every site free
constexpr Table<sites> unbonded{ 1, 1, 1, 1 };

// The amount of a site per volume
constexpr Expr site_density(Vec<components> amounts, Index site, Index component)
{ return sum(component, sites_per_molecule(site, component) * amounts(component)); }

// The association strength of two sites
constexpr Expr strength(Expr temperature, Index site, Index other)
{ return bond_volume(site, other) * expm1(bond_energy(site, other) / temperature); }

// The law of mass action, X_s (1 + sum_u rho_u X_u Delta_su) = 1, as a residual.
// The unknown fractions x come first, then the parameters of the equation.
constexpr auto site_balance = fluxion::function(
  [](Vec<sites> x, Expr temperature, Vec<components> amounts, Index site, Index other, Index component) {
    const Expr bonds =
      sum(other, site_density(amounts, other, component) * x(other) * strength(temperature, site, other));
    return fluxion::vec<sites>(site, x(site) * (1 + bonds) - 1);
  });

// The fraction of each site that is not bonded
constexpr auto site_fractions = fluxion::function([](Expr temperature, Vec<components> amounts) {
  return fluxion::implicit(site_balance, unbonded, temperature, amounts);
});

// The Helmholtz energy of association per volume
constexpr auto association =
  fluxion::function([](Expr temperature, Vec<components> amounts, Index site, Index component) {
    const Vec<sites> x = site_fractions(temperature, amounts);
    return gas_constant * temperature
           * sum(site, site_density(amounts, site, component) * (log(x(site)) + (1 - x(site)) / 2));
  });

// Its derivatives by the amounts, the chemical potentials, go through the site fractions
constexpr auto chemical_potentials = fluxion::function(
  [](Expr temperature, Vec<components> amounts) { return gradient(association(temperature, amounts), amounts); });

constexpr auto water_potential =
  fluxion::function([](Expr temperature) { return chemical_potentials(temperature, feed)(0); });

// The same at the solution, by Michelsen and Hendriks: R T sum_s n_s ln X_s
constexpr auto water_shortcut = fluxion::function([](Expr temperature, Index site) {
  const Vec<sites> x = site_fractions(temperature, feed);
  return gas_constant * temperature * sum(site, sites_per_molecule(site, 0) * log(x(site)));
});

constexpr auto free_water_donors =
  fluxion::function([](Expr temperature) { return site_fractions(temperature, feed)(0); });

}// namespace

int main()
{
  constexpr double temperature = 300.0;

  try {
    const double free = free_water_donors(temperature);
    if (std::isnan(free)) {
      std::println("Newton's method did not converge");
      return EXIT_FAILURE;
    }
    const double potential = water_potential(temperature);
    const double shortcut = water_shortcut(temperature);
    std::println("free water donors: {}", free);
    std::println(
      "chemical potential of water from association: {} J/mol, by the shortcut {} J/mol", potential, shortcut);

    constexpr double tolerance = 1.0e-10;
    return std::abs(potential - shortcut) <= tolerance * std::abs(shortcut) ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
}

#ifndef MIXTURE_HPP
#define MIXTURE_HPP

// The attraction parameter of a mixture, for the examples of sums over
// components and of their derivatives.

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/functions.hpp>
#include <fluxion/indexed.hpp>

#include <cstddef>

namespace mixture {

using fluxion::Expr;
using fluxion::Index;
using fluxion::Table;
using fluxion::Vec;

inline constexpr std::size_t components = 3;

// Methane, ethane and carbon dioxide, in SI units
inline constexpr Table<components> critical_attraction{ 0.2496, 0.6042, 0.3958 };
inline constexpr Table<components> critical_temperature{ 190.56, 305.32, 304.13 };
inline constexpr Table<components, components> interaction{
  { 0.0, -0.003, 0.092 },
  { -0.003, 0.0, 0.132 },
  { 0.092, 0.132, 0.0 },
};

// The composition of a feed stream, as mole fractions
inline constexpr Table<components> feed{ 0.7, 0.2, 0.1 };

// A formula that is used more than once is a function over an index
constexpr Expr pure_attraction(Expr temperature, Index species)
{ return critical_attraction(species) * exp(1 - temperature / critical_temperature(species)); }

// Van der Waals mixing rule. The indices are parameters of the lambda, but not arguments of a call.
inline constexpr auto attraction = fluxion::function([](Expr temperature, Vec<components> x, Index row, Index column) {
  const Expr pair = sqrt(pure_attraction(temperature, row) * pure_attraction(temperature, column));
  return sum(row, column, x(row) * x(column) * (1 - interaction(row, column)) * pair);
});

// A table can take the place of a vector, here to fix the composition
inline constexpr auto feed_attraction =
  fluxion::function([](Expr temperature) { return attraction(temperature, feed); });

}// namespace mixture

#endif

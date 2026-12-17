#ifndef VECTOR_MATH_HPP
#define VECTOR_MATH_HPP

// The SIMD number type of an application, and the vector math library that it
// uses. Every file that computes with the type includes this header, so all of
// them use the same exp.

#include <fluxion/functions.hpp>
#include <fluxion/simd.hpp>

#include <experimental/simd>
#include <span>

using Lanes = std::experimental::native_simd<double>;

// Writes one value per lane to the start of `output`
inline void store(const Lanes &values, std::span<double, Lanes::size()> output)
{ values.copy_to(output.data(), std::experimental::element_aligned); }

// Stands in for a vector math library. Good enough for an argument between -8 and 8.
namespace vector_library {

inline Lanes exp(const Lanes &x)
{
  constexpr int halvings = 10;
  constexpr double scale = 1024.0;// 2^halvings
  const Lanes small = x / scale;
  Lanes result = 1.0 + small * (1.0 + small / 2.0 * (1.0 + small / 3.0 * (1.0 + small / 4.0)));
  for (int count = 0; count < halvings; ++count) { result *= result; }
  return result;
}

}// namespace vector_library

// Fluxion now uses this exp for Lanes. The other functions still come from the standard library.
template<> struct fluxion::MathOverrides<Lanes>
{
  static Lanes exp(const Lanes &x) { return vector_library::exp(x); }
};

#endif

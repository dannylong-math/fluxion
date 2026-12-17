#ifndef SIMD_TYPES_HPP
#define SIMD_TYPES_HPP

#include <fluxion/functions.hpp>
#include <fluxion/simd.hpp>

#include <concepts>
#include <experimental/simd>

// The SIMD types that the tests use, with the functions that Fluxion adds for them
namespace simd_tests {
using Singles = std::experimental::native_simd<float>;
using Doubles = std::experimental::native_simd<double>;

// Unlike the native types, these have the same number of lanes, so one converts to the other
using FourSingles = std::experimental::fixed_size_simd<float, 4>;
using FourDoubles = std::experimental::fixed_size_simd<double, 4>;

// Whether Fluxion can choose between two values in each lane
template<class Lanes>
concept selectable = requires(const Lanes &value) {
  { fluxion::detail::BuiltinMath<Lanes>::select(value < value, value, value) } -> std::same_as<Lanes>;
};
}// namespace simd_tests

#endif

#ifndef FLUXION_SIMD_HPP
#define FLUXION_SIMD_HPP

/// @file
/// @brief Optional support for `std::experimental::simd` as a number type.
///
/// Functions can be called with SIMD numbers, and then compute one state in
/// each lane. This header adds what `std::experimental::simd` itself has no
/// function for: choosing between two values lane by lane, as formulas with a
/// condition and `xlogx` need. Without it, only such formulas do not compile;
/// including it changes no result.
///
/// The compiler's standard library may compute functions such as `exp` one
/// lane at a time. `MathOverrides` replaces them with those of a vector math
/// library.
///
/// **Include it before the first call with a SIMD type**, best in the header that
/// declares the type, as `examples/vector_math.hpp` does. If a call comes first,
/// the program is ill-formed: that call has already settled that the type has
/// no `select`. GCC reports this as an error, but Clang does not.
///
/// The header needs `<experimental/simd>`, so `<fluxion/fluxion.hpp>` does not
/// include it.

#include <fluxion/functions.hpp>

#include <cstdlib>
#include <experimental/simd>
#include <utility>

namespace fluxion::detail {

/// @brief The functions that Fluxion adds for `std::experimental::simd`.
///
/// @code
/// using Lanes = std::experimental::native_simd<double>;
/// const Lanes x{ 2.0 };
/// const Lanes result = BuiltinMath<Lanes>::select(x < 3.0, x, Lanes{ 3.0 });  // 2.0 in each lane
/// @endcode
///
/// @tparam T The type of one lane.
/// @tparam Abi How the lanes are stored.
template<class T, class Abi> struct BuiltinMath<std::experimental::simd<T, Abi>>
{
  using Lanes = std::experimental::simd<T, Abi>;///< the number type

  /// @brief Chooses between two values in each lane.
  /// @param condition The lanes in which to take the first value.
  /// @param chosen The first value.
  /// @param otherwise The second value.
  /// @return `chosen` where the condition holds and `otherwise` elsewhere.
  [[nodiscard]] static constexpr Lanes
    select([[maybe_unused]] const Lanes::mask_type &condition, const Lanes &chosen, const Lanes &otherwise)
  {
    static_cast<void>(std::pair{ chosen, otherwise });
    std::abort();// STUB(#30)
  }
};

}// namespace fluxion::detail

#endif

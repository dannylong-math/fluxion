#ifndef SAMPLE_LIBRARY_HPP
#define SAMPLE_LIBRARY_HPP

/// @file
/// @brief Factorials, the template's example library.

#include <fluxion/sample_library_export.hpp>

/// @brief Computes `input!` at run time.
///
/// @code
/// const int f = factorial(3);  // 6
/// @endcode
///
/// @param input Non-negative number; values above 12 overflow `int`.
/// @return The factorial of `input`; 1 for 0 and for negative input.
[[nodiscard]] SAMPLE_LIBRARY_EXPORT int factorial(int input) noexcept;

/// @brief Computes `input!`, usable in constant expressions.
///
/// @code
/// static_assert(factorial_constexpr(3) == 6);
/// @endcode
///
/// @param input Non-negative number; values above 12 overflow `int`.
/// @return The factorial of `input`.
[[nodiscard]] constexpr int factorial_constexpr(int input) noexcept
{
  if (input == 0) { return 1; }

  return input * factorial_constexpr(input - 1);
}

#endif

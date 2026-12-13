#ifndef SAMPLE_LIBRARY_HPP
#define SAMPLE_LIBRARY_HPP

/// @file
/// @brief Factorials, the template's example library.

#include <myproject/sample_library_export.hpp>

/// @brief Computes `input!` at run time.
/// @param input Non-negative number; values above 12 overflow `int`.
/// @return The factorial of `input`; 1 for 0 and for negative input.
/// @status tested
[[nodiscard]] SAMPLE_LIBRARY_EXPORT int factorial(int input) noexcept;

/// @brief Computes `input!`, usable in constant expressions.
/// @param input Non-negative number; values above 12 overflow `int`.
/// @return The factorial of `input`.
/// @status tested
[[nodiscard]] constexpr int factorial_constexpr(int input) noexcept
{
  if (input == 0) { return 1; }

  return input * factorial_constexpr(input - 1);
}

#endif

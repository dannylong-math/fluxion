// Adds the first harmonic numbers exactly and prints them as fractions.

#include <fluxion/number.hpp>

#include <cstdlib>
#include <exception>
#include <print>

int main()
{
  using fluxion::Number;
  constexpr int terms = 6;

  try {
    Number sum{};
    for (int term = 1; term <= terms; ++term) {
      sum = sum + Number{ 1 } / Number{ term };
      std::println("H({}) = {}/{}", term, sum.numerator(), sum.denominator());
    }
  } catch (const std::exception &) {
    return EXIT_FAILURE;// a sum outgrew 64 bits, or the output could not be written
  }
  return EXIT_SUCCESS;
}

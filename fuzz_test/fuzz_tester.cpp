#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>

#include <myproject/sample_library.hpp>

// Maps the fuzzer's bytes onto the small range of inputs for which the result fits in an int.
[[nodiscard]] static int checked_factorial(const std::uint8_t *Data, std::size_t Size)
{
  constexpr auto largest_input = 12;

  int checks = 0;
  for (std::size_t offset = 0; offset < Size; ++offset) {
    const int input = static_cast<int>(*std::next(Data, static_cast<std::ptrdiff_t>(offset))) % (largest_input + 1);
    if (factorial(input) != factorial_constexpr(input)) { std::abort(); }
    ++checks;
  }
  return checks;
}

// Fuzzer that checks the two factorial implementations against each other;
// the sanitizers report any undefined behavior the inputs provoke.
// cppcheck-suppress unusedFunction symbolName=LLVMFuzzerTestOneInput
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *Data, std::size_t Size)
{
  [[maybe_unused]] const int checks = checked_factorial(Data, Size);
  return 0;
}

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <numeric>

#include <fluxion/number.hpp>

using fluxion::Number;

// A number that breaks these rules would not compare equal to the same number made another way.
static void check_lowest_terms(const Number &number)
{
  if (number.denominator() <= 0 || std::gcd(number.numerator(), number.denominator()) != 1) { std::abort(); }
}

// Undoing an operation gives back the exact number it started from.
static void check_round_trips(const Number &lhs, const Number &rhs)
{
  check_lowest_terms(lhs);
  check_lowest_terms(rhs);

  const Number sum = lhs + rhs;
  check_lowest_terms(sum);
  if (sum != rhs + lhs || sum - rhs != lhs) { std::abort(); }

  const Number product = lhs * rhs;
  check_lowest_terms(product);
  if (product != rhs * lhs || product / rhs != lhs) { std::abort(); }
}

// Fuzzer that does exact arithmetic on two fractions made from the input;
// the sanitizers report any overflow that the library does not.
// cppcheck-suppress unusedFunction symbolName=LLVMFuzzerTestOneInput
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t *Data, std::size_t Size)
{
  std::array<std::int64_t, 4> parts{};
  if (Size < sizeof(parts)) { return 0; }
  std::memcpy(parts.data(), Data, sizeof(parts));

  try {
    const auto &[lhs_top, lhs_bottom, rhs_top, rhs_bottom] = parts;
    check_round_trips(Number{ lhs_top } / Number{ lhs_bottom }, Number{ rhs_top } / Number{ rhs_bottom });
  } catch (const fluxion::expression_error &) {
    return 0;// overflow and division by zero are reported, as they should be
  }
  return 0;
}

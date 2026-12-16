#ifndef FLUXION_NUMBER_HPP
#define FLUXION_NUMBER_HPP

/// @file
/// @brief Exact numbers for the coefficients of expressions, and the error that
/// the library reports mistakes with.

#include <concepts>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <type_traits>

/// @brief Compile-time symbolic math.
namespace fluxion {

/// @brief Reports a mistake in an expression, such as a division by zero.
///
/// Expressions are normally built at compile time, where throwing this is a
/// compile error that points at the mistake. Built at run time, the same
/// expression throws, so the mistake can be caught and tested.
///
/// @code
/// constexpr Number bad = Number{ 1 } / Number{ 0 };  // does not compile
///
/// try {
///   const Number number = Number{ 1 } / Number{ 0 };
/// } catch (const expression_error &error) {
///   std::println("{}", error.what());
/// }
/// @endcode
class expression_error : public std::logic_error
{
public:
  /// @brief Creates the error.
  /// @param message What the mistake is, returned by `what()`.
  explicit expression_error(const std::string &message) : std::logic_error{ message } {}
};

/// @brief An integer type that holds numbers: not `bool`, not a character type,
/// and not wider than 64 bits.
template<class T>
concept integer_number =
  std::integral<T> && sizeof(T) <= sizeof(std::int64_t)
  && !std::same_as<std::remove_cv_t<T>, bool> && !std::same_as<std::remove_cv_t<T>, char>
  && !std::same_as<std::remove_cv_t<T>, wchar_t> && !std::same_as<std::remove_cv_t<T>, char8_t>
  && !std::same_as<std::remove_cv_t<T>, char16_t> && !std::same_as<std::remove_cv_t<T>, char32_t>;

/// @brief A floating-point type whose values a `double` holds without loss,
/// such as `float` and `double`.
///
/// `long double` is one only where it is no wider than `double`. Elsewhere,
/// storing it in a `Number` would silently drop digits.
template<class T>
concept double_number = std::floating_point<T> && std::numeric_limits<T>::digits <= std::numeric_limits<double>::digits
                        && std::numeric_limits<T>::max_exponent <= std::numeric_limits<double>::max_exponent;

/// @brief A coefficient: an exact integer or fraction, or a `double`.
///
/// Numbers made from integers are exact, and so is all arithmetic between
/// them; dividing them gives a fraction in lowest terms. Numbers made from
/// floating-point values are `double`, and so is every result that involves
/// one.
///
/// The numerator and the denominator of an exact number have at most 63 bits
/// and a sign: from -(2^63 - 1) to 2^63 - 1. Arithmetic that goes over this
/// throws `expression_error` and never wraps around.
///
/// @code
/// constexpr Number third = Number{ 1 } / Number{ 3 };
/// static_assert(third + third + third == Number{ 1 });
/// static_assert(!(third * Number{ 0.5 }).is_exact());
/// @endcode
class Number
{
public:
  /// @brief Creates an exact 0.
  constexpr Number() = default;

  /// @brief Creates an exact integer.
  /// @param value The integer.
  /// @throws expression_error if `value` is outside -(2^63 - 1) to 2^63 - 1.
  template<integer_number T> explicit constexpr Number(T value) : numerator_{ static_cast<std::int64_t>(value) }
  {
    // Only a 64-bit integer can be out of range. An unsigned one that is too
    // large becomes negative when it is converted.
    if constexpr (sizeof(T) == sizeof(std::int64_t)) {
      constexpr std::int64_t lowest = std::unsigned_integral<T> ? 0 : -limit;
      if (numerator_ < lowest) {
        throw expression_error{ "Integers must be in the interval [-(2^63 - 1), 2^63 - 1]\nProvided integer: "
                                + std::to_string(value) };
      }
    }
  }

  /// @brief Creates a `double`, which is not exact even if its value is whole.
  /// @param value The value; a `long double` does not compile where it would lose digits.
  template<double_number T>
  explicit constexpr Number(T value) noexcept : value_{ static_cast<double>(value) }, exact_{ false }
  {}

  /// @brief Tells whether the number is an exact integer or fraction.
  /// @return `true` for an exact number, `false` for a `double`.
  [[nodiscard]] constexpr bool is_exact() const noexcept { return exact_; }

  /// @brief Numerator of an exact number in lowest terms; it carries the sign.
  /// @return The numerator; the value itself for an integer.
  /// @throws expression_error if the number is a `double`.
  [[nodiscard]] constexpr std::int64_t numerator() const
  {
    require_exact();
    return numerator_;
  }

  /// @brief Denominator of an exact number in lowest terms.
  /// @return The denominator, which is positive; 1 for an integer.
  /// @throws expression_error if the number is a `double`.
  [[nodiscard]] constexpr std::int64_t denominator() const
  {
    require_exact();
    return denominator_;
  }

  /// @brief Converts the number to a floating-point type, such as `float` or `double`.
  ///
  /// Exact numbers are rounded only here, so each precision gets its own
  /// closest value: `to<float>()` and `to<double>()` of 1/3 differ.
  /// @tparam T The type to convert to.
  /// @return The value of a `double`, rounded to `T`. For an exact number, the
  /// quotient of numerator and denominator, computed in `double` or in `T` if
  /// that is wider, and rounded to `T`.
  template<std::floating_point T> [[nodiscard]] constexpr T to() const noexcept
  {
    using Wide = std::common_type_t<T, double>;
    if (!exact_) { return static_cast<T>(value_); }
    return static_cast<T>(static_cast<Wide>(numerator_) / static_cast<Wide>(denominator_));
  }

  /// @brief Compares value and kind: an exact 2 is not equal to the `double` 2.0.
  /// @param other The number to compare with.
  /// @return `true` if both are the same exact number, or `double`s that compare equal.
  [[nodiscard]] constexpr bool operator==(const Number &other) const = default;

  /// @brief Negates the number.
  /// @return The negated number, exact if this one is.
  [[nodiscard]] constexpr Number operator-() const noexcept
  { return exact_ ? Number{ Fraction{ .numerator = -numerator_, .denominator = denominator_ } } : Number{ -value_ }; }

  /// @brief Adds two numbers.
  /// @param other The number to add.
  /// @return The sum, exact if both numbers are.
  /// @throws expression_error if the exact sum, or a step on the way to it, overflows.
  [[nodiscard]] constexpr Number operator+(const Number &other) const
  {
    if (!exact_ || !other.exact_) { return Number{ to<double>() + other.to<double>() }; }
    // Knuth, The Art of Computer Programming, 4.5.1: the result is in lowest
    // terms, and the steps overflow later than cross-multiplying does.
    const std::int64_t shared = std::gcd(denominator_, other.denominator_);
    const std::int64_t scale = other.denominator_ / shared;
    const std::int64_t other_scale = denominator_ / shared;
    const std::int64_t sum = add(multiply(numerator_, scale), multiply(other.numerator_, other_scale));
    const std::int64_t common = std::gcd(sum, shared);
    return Number{ Fraction{
      .numerator = sum / common,
      .denominator = multiply(other_scale, other.denominator_ / common),
    } };
  }

  /// @brief Subtracts a number.
  /// @param other The number to subtract.
  /// @return The difference, exact if both numbers are.
  /// @throws expression_error if the exact difference, or a step on the way to it, overflows.
  [[nodiscard]] constexpr Number operator-(const Number &other) const { return *this + (-other); }

  /// @brief Multiplies two numbers.
  /// @param other The number to multiply by.
  /// @return The product, exact if both numbers are.
  /// @throws expression_error if the exact product overflows.
  [[nodiscard]] constexpr Number operator*(const Number &other) const
  {
    if (!exact_ || !other.exact_) { return Number{ to<double>() * other.to<double>() }; }
    // Cancel first: the products are then in lowest terms, and overflow only if the result does.
    const std::int64_t cancel = std::gcd(numerator_, other.denominator_);
    const std::int64_t other_cancel = std::gcd(other.numerator_, denominator_);
    return Number{ Fraction{
      .numerator = multiply(numerator_ / cancel, other.numerator_ / other_cancel),
      .denominator = multiply(denominator_ / other_cancel, other.denominator_ / cancel),
    } };
  }

  /// @brief Divides by a number.
  /// @param other The number to divide by.
  /// @return The quotient, exact if both numbers are.
  /// @throws expression_error if `other` is zero, exact or not, or if the exact quotient overflows.
  [[nodiscard]] constexpr Number operator/(const Number &other) const
  {
    if (other.to<double>() == 0.0) { throw expression_error{ "division by zero" }; }
    if (!exact_ || !other.exact_) { return Number{ to<double>() / other.to<double>() }; }
    const bool negative = other.numerator_ < 0;
    return *this
           * Number{ Fraction{
             .numerator = negative ? -other.denominator_ : other.denominator_,
             .denominator = negative ? -other.numerator_ : other.numerator_,
           } };
  }

private:
  /// Largest numerator and denominator. The smallest is `-limit`, not one less,
  /// so that every number can be negated.
  static constexpr std::int64_t limit = std::numeric_limits<std::int64_t>::max();

  /// @brief A fraction in lowest terms. Naming its parts keeps them from being swapped.
  ///
  /// @code
  /// return Number{ Fraction{ .numerator = -numerator_, .denominator = denominator_ } };
  /// @endcode
  struct Fraction
  {
    std::int64_t numerator;///< carries the sign
    std::int64_t denominator;///< positive
  };

  /// @brief Creates an exact number from a fraction.
  /// @param fraction The fraction, which is in lowest terms already.
  explicit constexpr Number(Fraction fraction) noexcept
    : numerator_{ fraction.numerator }, denominator_{ fraction.denominator }
  {}

  /// @brief Throws unless the number is exact.
  constexpr void require_exact() const
  {
    if (!exact_) { throw expression_error{ "a double has no exact numerator and denominator" }; }
  }

  /// @brief Adds integers from `-limit` to `limit`.
  /// @param lhs The first integer.
  /// @param rhs The second integer.
  /// @return The sum, from `-limit` to `limit`.
  /// @throws expression_error if the sum is out of range.
  [[nodiscard]] static constexpr std::int64_t add(std::int64_t lhs, std::int64_t rhs)
  {
    if (rhs > 0 ? lhs > limit - rhs : lhs < -limit - rhs) {
      throw expression_error{ "integer overflow in a sum of exact numbers" };
    }
    return lhs + rhs;
  }

  /// @brief Multiplies integers from `-limit` to `limit`.
  /// @param lhs The first integer.
  /// @param rhs The second integer.
  /// @return The product, from `-limit` to `limit`.
  /// @throws expression_error if the product is out of range.
  [[nodiscard]] static constexpr std::int64_t multiply(std::int64_t lhs, std::int64_t rhs)
  {
    const std::int64_t size = lhs < 0 ? -lhs : lhs;
    const std::int64_t other_size = rhs < 0 ? -rhs : rhs;
    if (size != 0 && other_size > limit / size) {
      throw expression_error{ "integer overflow in a product of exact numbers" };
    }
    return lhs * rhs;
  }

  std::int64_t numerator_{ 0 };///< 0 for a `double`
  std::int64_t denominator_{ 1 };///< positive; 1 for a `double`
  double value_{ 0.0 };///< 0 for an exact number
  bool exact_{ true };
};

}// namespace fluxion

#endif

// Calls a function with a number type of the application: a value together
// with its rate of change, which the application already uses elsewhere.

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/functions.hpp>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <print>

// Everything Fluxion needs to know about the type is in its own namespace
namespace motion {

struct Rate
{
  // The rate is per second
  double value = 0.0;
};

class Changing
{
public:
  // A plain number does not change. Fluxion makes the constants of a formula this way.
  explicit constexpr Changing(double value, Rate rate = {}) : value_{ value }, rate_{ rate.value } {}

  [[nodiscard]] constexpr double value() const { return value_; }
  [[nodiscard]] constexpr double rate() const { return rate_; }

  friend constexpr Changing operator-(const Changing &x) { return Changing{ -x.value_, { -x.rate_ } }; }
  friend constexpr Changing operator+(const Changing &lhs, const Changing &rhs)
  { return Changing{ lhs.value_ + rhs.value_, { lhs.rate_ + rhs.rate_ } }; }
  friend constexpr Changing operator-(const Changing &lhs, const Changing &rhs)
  { return Changing{ lhs.value_ - rhs.value_, { lhs.rate_ - rhs.rate_ } }; }
  friend constexpr Changing operator*(const Changing &lhs, const Changing &rhs)
  { return Changing{ lhs.value_ * rhs.value_, { (lhs.rate_ * rhs.value_) + (lhs.value_ * rhs.rate_) } }; }
  friend constexpr Changing operator/(const Changing &lhs, const Changing &rhs)
  {
    const double quotient = lhs.value_ / rhs.value_;
    return Changing{ quotient, { (lhs.rate_ - (quotient * rhs.rate_)) / rhs.value_ } };
  }

private:
  double value_;
  double rate_;
};

// The formula below uses these math functions, so the type needs no others, such
// as log or pow. Fluxion finds them by the type of their argument.
Changing exp(const Changing &x)
{
  const double result = std::exp(x.value());
  return Changing{ result, { result * x.rate() } };
}

Changing sin(const Changing &x) { return Changing{ std::sin(x.value()), { std::cos(x.value()) * x.rate() } }; }

Changing cos(const Changing &x) { return Changing{ std::cos(x.value()), { -std::sin(x.value()) * x.rate() } }; }

// Optional: both at once, because each one needs the other for its rate
fluxion::SinCos<Changing> sincos(const Changing &x)
{
  const double sine = std::sin(x.value());
  const double cosine = std::cos(x.value());
  return { .sin = Changing{ sine, { cosine * x.rate() } }, .cos = Changing{ cosine, { -sine * x.rate() } } };
}

}// namespace motion

namespace {

using fluxion::Expr;

constexpr auto signal =
  fluxion::function([](Expr phase, Expr damping) { return exp(-damping * phase) * (3 * sin(phase) + 4 * cos(phase)); });

}// namespace

int main()
{
  constexpr double speed = 2.0;
  constexpr double damping = 0.5;

  try {
    const motion::Changing phase{ 0.0, { speed } };
    const motion::Changing result = signal(phase, motion::Changing{ damping });
    std::println("signal = {}, changing by {} per second", result.value(), result.rate());

    // At phase 0 the signal is 4 and its derivative by the phase is 3 - 4 * damping
    constexpr double value = 4.0;
    constexpr double rate = (3.0 - (value * damping)) * speed;
    constexpr double tolerance = 1.0e-12;
    const bool correct = std::abs(result.value() - value) < tolerance && std::abs(result.rate() - rate) < tolerance;
    return correct ? EXIT_SUCCESS : EXIT_FAILURE;
  } catch (const std::exception &) {
    return EXIT_FAILURE;// the output could not be written
  }
}

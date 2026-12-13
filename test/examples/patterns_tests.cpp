// Reference for writing tests with boost-ext/ut in this project. It is
// compiled and run with the other tests, so every pattern here works.
// See test/TESTING.md for the conventions.
#include <boost/ut.hpp>

#include <array>
#include <cmath>
#include <concepts>
#include <limits>
#include <ranges>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace examples {
// Stand-ins for code under test.
template<std::floating_point T> [[nodiscard]] constexpr T lerp(T start, T stop, T weight) noexcept
{ return start + (weight * (stop - start)); }

[[nodiscard]] inline double checked_sqrt(double value)
{
  if (value < 0.0) { throw std::domain_error("negative input"); }
  return std::sqrt(value);
}
}// namespace examples

namespace {
using namespace boost::ut;

// Floating-point comparisons need a tolerance that fits the type.
template<std::floating_point T> constexpr T tol = std::numeric_limits<T>::epsilon() * T{ 4 };

const suite<"examples"> examples_suite = [] {
  // 1. One test case run for several types: the type is added to the name.
  tag("fn:examples::lerp") / "endpoints are exact"_test = []<std::floating_point T> {
    expect(examples::lerp(T{ 1 }, T{ 3 }, T{ 0 }) == T{ 1 });
    expect(examples::lerp(T{ 1 }, T{ 3 }, T{ 1 }) == T{ 3 });
  } | std::tuple<float, double, long double>{};

  // 2. Types times a table of inputs, with a message that names the failing case.
  tag("fn:examples::lerp") / "midpoints"_test = []<std::floating_point T> {
    struct Case
    {
      T start;
      T stop;
      T weight;
      T want;
    };
    constexpr std::array cases{
      Case{ T{ 0 }, T{ 2 }, T{ 0.5 }, T{ 1 } },
      Case{ T{ -1 }, T{ 1 }, T{ 0.5 }, T{ 0 } },
      Case{ T{ 2 }, T{ 4 }, T{ 0.25 }, T{ 2.5 } },
    };
    for (const auto &[start, stop, weight, want] : cases) {
      expect(approx(examples::lerp(start, stop, weight), want, tol<T>))
        << "start=" << start << " stop=" << stop << " weight=" << weight;
    }
  } | std::tuple<float, double>{};

  // 3. One test case per value: the value is added to the name. Tables of
  //    inputs are named constants (clang-tidy flags bare numbers elsewhere).
  constexpr std::array outside_weights{ -1.0, 2.0, 10.0 };
  tag("fn:examples::lerp") / "weights outside [0,1] extrapolate"_test = [](double weight) {
    expect(approx(examples::lerp(0.0, 1.0, weight), weight, tol<double>));
  } | outside_weights;

  // 4. Exceptions.
  tag("fn:examples::checked_sqrt") / "rejects negative input"_test = [] {
    expect(throws<std::domain_error>([] { static_cast<void>(examples::checked_sqrt(-1.0)); }));
    expect(nothrow([] { static_cast<void>(examples::checked_sqrt(1.0)); }));
  };

  // 5. Nested sections share setup; fatal() stops the test case when a
  //    precondition for the rest of it fails.
  tag("fn:examples::checked_sqrt") / "perfect squares"_test = [] {
    const std::vector squares{ 0.0, 1.0, 4.0, 9.0 };
    expect(fatal(squares.size() == 4_ul));
    should("give whole roots") = [&] {
      for (const auto [root, square] : std::views::enumerate(squares)) {
        expect(examples::checked_sqrt(square) == static_cast<double>(root));
      }
    };
  };

  // 6. Slow tests get the `slow` tag so the inner loop can skip them: ./tests '!slow'
  tag("fn:examples::lerp") / tag("slow") / "many weights stay finite"_test = [] {
    constexpr int steps = 100'000;
    constexpr double huge = 1e300;
    for (int i = 0; i <= steps; ++i) {
      const double weight = static_cast<double>(i) / steps;
      expect(fatal(std::isfinite(examples::lerp(-huge, huge, weight))));
    }
  };
};
}// namespace

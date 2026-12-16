#include <boost/ut.hpp>

#include <fluxion/number.hpp>

#include <concepts>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <tuple>

namespace {
using namespace boost::ut;
using fluxion::expression_error;
using fluxion::Number;

constexpr std::int64_t largest = std::numeric_limits<std::int64_t>::max();

// Evaluates `make` and tells whether it threw an expression_error.
template<class Make> [[nodiscard]] bool reports(Make make)
{
  try {
    static_cast<void>(make());
  } catch (const expression_error &) {
    return true;
  }
  return false;
}

// Throwing is not a constant expression, so what is reported is tested at run time.
const suite<"number"> number_suite = [] {
  tag("fn:fluxion::expression_error::expression_error") / "carries its message"_test = [] {
    const expression_error error{ "sizes differ" };
    expect(std::string_view{ error.what() } == std::string_view{ "sizes differ" });
    expect(throws<std::logic_error>([] { throw expression_error{ "also a logic_error" }; }));
  };

  // The constructor is compiled once for each type, and each copy has its own
  // coverage: the constexpr tests do not count as a run of it.
  tag("fn:fluxion::Number::Number") / "keeps integers that fit"_test = []<std::integral T> {
    expect(Number{ T{ 1 } }.numerator() == 1_l);
    expect(Number{ std::numeric_limits<T>::max() / T{ 2 } }.is_exact());
  } | std::tuple<int, std::int64_t, std::uint64_t>{};

  tag("fn:fluxion::Number::Number") / "reports integers that do not fit"_test = [] {
    expect(reports([] { return Number{ std::numeric_limits<std::uint64_t>::max() }; }));
    expect(reports([] { return Number{ static_cast<std::uint64_t>(largest) + 1U }; }));
    expect(reports([] { return Number{ std::numeric_limits<std::int64_t>::min() }; }));
  };

  tag("fn:fluxion::Number::Number") / "the error names the integer that does not fit"_test = [] {
    try {
      static_cast<void>(Number{ std::numeric_limits<std::uint64_t>::max() });
      expect(false) << "nothing was thrown";
    } catch (const expression_error &error) {
      expect(std::string_view{ error.what() }
             == std::string_view{ "Integers must be in the interval [-(2^63 - 1), 2^63 - 1]\n"
                                  "Provided integer: 18446744073709551615" });
    }
  };

  // Run here as well as in the constexpr tests: there the conversions are
  // constants, and coverage only sees what runs.
  tag("fn:fluxion::Number::to") / "converts to a precision"_test = []<std::floating_point T> {
    expect((Number{ 1 } / Number{ 3 }).to<T>() == T{ 1 } / T{ 3 });
    expect(Number{ 1.0 }.to<T>() == T{ 1 });
  } | std::tuple<float, double, long double>{};

  tag("fn:fluxion::Number::numerator") / tag("fn:fluxion::Number::denominator") / "a double has neither"_test = [] {
    expect(reports([] { return Number{ 1.0 }.numerator(); }));
    expect(reports([] { return Number{ 1.0 }.denominator(); }));
  };

  tag("fn:fluxion::Number::operator+") / tag("fn:fluxion::Number::operator-") / "reports overflow of a sum"_test = [] {
    expect(reports([] { return Number{ largest } + Number{ 1 }; }));
    expect(reports([] { return Number{ -largest } + Number{ -1 }; }));
    expect(reports([] { return Number{ -largest } - Number{ 1 }; }));
    // The common denominator does not fit
    expect(reports([] { return Number{ 1 } / Number{ largest } + Number{ 1 } / Number{ largest - 1 }; }));
  };

  tag("fn:fluxion::Number::operator*") / "reports overflow of a product"_test = [] {
    expect(reports([] { return Number{ largest } * Number{ 2 }; }));
    expect(reports([] { return Number{ 2 } * Number{ -largest }; }));
    expect(reports([] { return Number{ 1 } / Number{ largest } * (Number{ 1 } / Number{ 2 }); }));
    // Twice 2^62 is one more than the largest number
    constexpr std::int64_t half = (largest / 2) + 1;
    expect(reports([] { return Number{ half } * Number{ 2 }; }));
    expect(not reports([] { return Number{ half - 1 } * Number{ 2 }; }));
  };

  tag("fn:fluxion::Number::operator/") / "reports division by zero and overflow"_test = [] {
    expect(reports([] { return Number{ 1 } / Number{ 0 }; }));
    expect(reports([] { return Number{ 1.0 } / Number{ 0 }; }));
    expect(reports([] { return Number{ 1 } / Number{ 0.0 }; }));
    expect(reports([] { return Number{ largest } / (Number{ 1 } / Number{ 2 }); }));
  };
};
}// namespace

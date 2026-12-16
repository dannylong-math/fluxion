#include <boost/ut.hpp>

#include <fluxion/number.hpp>

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string_view>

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

  tag("fn:fluxion::Number::Number") / "reports integers that do not fit"_test = [] {
    expect(reports([] { return Number{ std::numeric_limits<std::uint64_t>::max() }; }));
    expect(reports([] { return Number{ static_cast<std::uint64_t>(largest) + 1U }; }));
    expect(reports([] { return Number{ std::numeric_limits<std::int64_t>::min() }; }));
  };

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

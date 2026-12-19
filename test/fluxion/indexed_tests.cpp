#include <boost/ut.hpp>

#include <fluxion/indexed.hpp>
#include <fluxion/number.hpp>

#include <array>
#include <cstddef>
#include <execution>
#include <limits>

namespace {
using namespace boost::ut;
using fluxion::expression_error;
using fluxion::Table;

// Halves add up exactly in any order, so every policy gives the same sum
constexpr std::size_t halves_size = 1001;
constexpr double half = 0.5;
constexpr double halves_sum = 500.5;
constexpr double halves_dot = 250.25;
constexpr Table<halves_size> halves{ [](std::size_t) { return half; } };

template<class Policy> bool adds_up(const Policy &policy)
{ return sum(policy, halves) == halves_sum && dot(policy, halves, halves) == halves_dot; }

const suite<"indexed"> indexed_suite = [] {
  tag("fn:fluxion::sum") / tag("fn:fluxion::dot") / "every policy adds up a table at run time"_test = [] {
    expect(adds_up(std::execution::seq));
    expect(adds_up(std::execution::unseq));
    expect(adds_up(std::execution::par));
    expect(adds_up(std::execution::par_unseq));
    expect(sum(halves) == halves_sum);
    expect(dot(halves, halves) == halves_dot);
  };

  tag("fn:fluxion::Table::Table") / "the number of entries has to match"_test = [] {
    expect(throws<expression_error>([] { static_cast<void>(Table<3>{ 1, 2 }); }));
    expect(throws<expression_error>([] { static_cast<void>(Table<3>{ 1, 2, 3, 4 }); }));
    expect(throws<expression_error>([] { static_cast<void>(Table<2, 2>{ { 1, 2 } }); }));
    expect(throws<expression_error>([] { static_cast<void>(Table<2, 2>{ { 1, 2 }, { 3 } }); }));
  };

  tag("fn:fluxion::Table::Table") / "every entry is finite"_test =
    [](double entry) {
      expect(throws<expression_error>([entry] { static_cast<void>(Table<2>{ 1.0, entry }); }));
      expect(throws<expression_error>([entry] { static_cast<void>(Table<1, 2>{ { 1.0, entry } }); }));
      expect(
        throws<expression_error>([entry] { static_cast<void>(Table<2>{ [entry](std::size_t) { return entry; } }); }));
    }
    | std::array{ std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(),
        std::numeric_limits<double>::quiet_NaN() };

  tag("fn:fluxion::Table::operator()") / "a position outside the table is a mistake"_test = [] {
    const Table<2, 3> table{ { 1, 2, 3 }, { 4, 5, 6 } };
    expect(table(1, 2) == 6.0_d);
    expect(throws<expression_error>([&table] { static_cast<void>(table(2, 0)); }));
    expect(throws<expression_error>([&table] { static_cast<void>(table(0, 3)); }));
    expect(throws<expression_error>([&table] { static_cast<void>(table(-1, 1)); }));
  };
};
}// namespace

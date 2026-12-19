#include <boost/ut.hpp>

#include <fluxion/indexed.hpp>
#include <fluxion/number.hpp>

#include <array>
#include <cstddef>
#include <limits>

namespace {
using namespace boost::ut;
using fluxion::expression_error;
using fluxion::Table;

// Inexact entries whose sum depends on the order, see indexed_constexpr_tests.cpp
constexpr Table<8> cancelling{ 0.1, 0.7, 1e16, 0.3, -1e16, 0.9, 0.11, 0.13 };
constexpr Table<8> ones{ [](std::size_t) { return 1; } };

const suite<"indexed"> indexed_suite = [] {
  tag("fn:fluxion::sum") / tag("fn:fluxion::dot")
    / "a call at run time gives the constant to the last digit"_test = [] {
    constexpr double constant_sum = sum(cancelling);
    constexpr double constant_dot = dot(cancelling, ones);
    const Table<8> entries = cancelling;
    expect(sum(entries) == constant_sum);
    expect(dot(entries, ones) == constant_dot);
    expect(dot(ones, entries) == constant_dot);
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

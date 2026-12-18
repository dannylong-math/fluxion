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

const suite<"indexed"> indexed_suite = [] {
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
    | std::array{
        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(),
        std::numeric_limits<double>::quiet_NaN(),
      };

  tag("fn:fluxion::Table::operator()") / "a position outside the table is a mistake"_test = [] {
    const Table<2, 3> table{ { 1, 2, 3 }, { 4, 5, 6 } };
    expect(table(1, 2) == 6.0_d);
    expect(throws<expression_error>([&table] { static_cast<void>(table(2, 0)); }));
    expect(throws<expression_error>([&table] { static_cast<void>(table(0, 3)); }));
    expect(throws<expression_error>([&table] { static_cast<void>(table(-1, 1)); }));
  };
};
}// namespace

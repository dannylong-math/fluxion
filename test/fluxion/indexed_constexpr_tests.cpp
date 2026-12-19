#include <boost/ut.hpp>

#include <fluxion/expr.hpp>
#include <fluxion/indexed.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <execution>
#include <span>
#include <type_traits>
#include <utility>

#include "../static_expect.hpp"

// Apart from the tests of Table, these tests check which calls compile and the type they return, without making one.
namespace indexed_tests {
using fluxion::Expr;
using fluxion::Index;
using fluxion::Mat;
using fluxion::Table;
using fluxion::Unrolled;
using fluxion::Vec;

constexpr Table<3> covolume{ 1, 2.5, 4 };
constexpr Table<3> feed{ 0.5, 0.25, 0.25 };
constexpr Table<2, 3> coefficients{ { 1, 0, 2 }, { 0, 3, 0 } };
constexpr double second_covolume = 2.5;
constexpr double total_covolume = 7.5;
constexpr double feed_covolume = 2.125;
constexpr Table<1> single{ 0.5 };
constexpr Table<1, 1> single_row{ { 0.5 } };

// The entries as they should be in memory
constexpr std::array covolume_entries{ 1.0, 2.5, 4.0 };
constexpr std::array coefficient_entries{ 1.0, 0.0, 2.0, 0.0, 3.0, 0.0 };
constexpr std::array single_entry{ 0.5 };
constexpr std::array square_entries{ 0.0, 1.0, 4.0 };
constexpr std::array counted_entries{ 0.0, 1.0, 2.0, 3.0, 4.0, 5.0 };

constexpr std::array<int, 3> squares{ 0, 1, 4 };
constexpr Table<3> computed{ [](std::size_t entry) { return squares.at(entry); } };
constexpr Table<2, 3> counted{ [](std::size_t row, std::size_t column) { return (3 * row) + column; } };

// A table of 200 components, as large as the plan expects
constexpr std::size_t many = 200;
constexpr Table<many, many> large{ [](std::size_t row, std::size_t column) { return row == column ? 1 : 0; } };

struct Mixture
{
  // A class can hold the data of a mixture
  static constexpr Table<2> mass{ 28.0, 32.0 };
};

template<std::size_t... Extents>
constexpr bool holds(const Table<Extents...> &table, const std::array<double, (Extents * ...)> &entries)
{ return std::ranges::equal(std::span{ table.data(), table.size() }, entries); }

template<class Object, class... Subscripts>
concept subscripted = std::invocable<const Object &, Subscripts...>;

template<class Result, class Object, class... Subscripts>
concept selects =
  subscripted<Object, Subscripts...> && std::same_as<std::invoke_result_t<const Object &, Subscripts...>, Result>;

template<class Result, class... Args>
concept sums = requires(const Args &...args) {
  { sum(args...) } -> std::same_as<Result>;
};

template<class... Args>
concept multiplied = requires(const Args &...args) { prod(args...); };

template<class Result, class Lhs, class Rhs>
concept dots = requires(const Lhs &lhs, const Rhs &rhs) {
  { dot(lhs, rhs) } -> std::same_as<Result>;
};

template<class Result, class Policy, class Lhs, class Rhs>
concept dots_with_policy = requires(const Policy &policy, const Lhs &lhs, const Rhs &rhs) {
  { dot(policy, lhs, rhs) } -> std::same_as<Result>;
};

// A policy has no effect while compiling, so every policy gives the same sums there
constexpr std::size_t ones_size = 13;// enough for std::reduce to group the additions, with some left over
constexpr double ones_sum = 13.0;
constexpr Table<ones_size> ones{ [](std::size_t) { return 1; } };

template<class Policy> constexpr bool adds_up(const Policy &policy)
{
  return sum(policy, covolume) == total_covolume && dot(policy, feed, covolume) == feed_covolume
         && sum(policy, ones) == ones_sum && dot(policy, ones, ones) == ones_sum;
}

// A type without a reference stands for a temporary
template<class Lhs, class Rhs>
concept dots_with_temporary = requires { dot(std::declval<Lhs>(), std::declval<Rhs>()); };

template<class Symbol>
concept made_from_entries = requires { Symbol{ { 1, 2, 3 } }; };

template<class Symbol>
concept made_from_rows = requires { Symbol{ { { 1, 2, 3 }, { 1, 2, 3 } } }; };

template<class Vector>
concept dots_with_entries = requires(const Vector &vector) { dot(vector, { 1, 2, 3 }); };

template<class Selected, class Element>
concept builds_vector = requires(Selected index, Element element) {
  { fluxion::vec<3>(index, element) } -> std::same_as<Vec<3>>;
};
}// namespace indexed_tests

namespace {
using namespace boost::ut;
using namespace indexed_tests;

const suite<"indexed_constexpr_table"> table_suite = [] {
  tag("fn:fluxion::Table::Table") / "a table holds the entries that it is given"_test = [] {
    STATIC_EXPECT(holds(covolume, covolume_entries));
    STATIC_EXPECT(holds(single, single_entry));
  };

  tag("fn:fluxion::Table::Table") / "entries are stored row by row"_test = [] {
    STATIC_EXPECT(holds(coefficients, coefficient_entries));
    STATIC_EXPECT(holds(single_row, single_entry));
    STATIC_EXPECT(sizeof(coefficients) == coefficients.size() * sizeof(double));
  };

  tag("fn:fluxion::Table::Table") / "a table can be computed"_test = [] {
    STATIC_EXPECT(holds(computed, square_entries));
    STATIC_EXPECT(holds(counted, counted_entries));
  };

  tag("fn:fluxion::Table::Table")
    / "a large table fits the default limits"_test = [] { STATIC_EXPECT(large.size() == many * many); };

  tag("fn:fluxion::Table::Table") / "a table of another size is rejected"_test = [] {
    STATIC_EXPECT(!std::constructible_from<Table<2>, const Table<3> &>);
    STATIC_EXPECT(!std::constructible_from<Table<3, 2>, const Table<2, 3> &>);
  };
};

const suite<"indexed_constexpr_table_use"> table_use_suite = [] {
  tag("fn:fluxion::Table::operator()") / "integers select an entry"_test = [] {
    STATIC_EXPECT(covolume(1) == second_covolume);
    STATIC_EXPECT(coefficients(1, 1) == coefficients(0, 0) + coefficients(0, 2));
    STATIC_EXPECT(large(many - 1, many - 1) > large(many - 1, 0));
  };

  tag("fn:fluxion::Table::operator()") / "a table can be a static member"_test = [] {
    STATIC_EXPECT(Mixture::mass(0) < Mixture::mass(1));
    STATIC_EXPECT(std::is_trivially_copyable_v<Table<2>>);
  };

  tag("fn:fluxion::sum")
    / "the sum of a table is a number"_test = [] { STATIC_EXPECT(sum(covolume) == total_covolume); };

  tag("fn:fluxion::dot")
    / "the product of two tables is a number"_test = [] { STATIC_EXPECT(dot(feed, covolume) == feed_covolume); };
};

const suite<"indexed_constexpr_policies"> policies_suite = [] {
  tag("fn:fluxion::sum") / tag("fn:fluxion::dot") / "a policy has no effect while compiling"_test = [] {
    STATIC_EXPECT(adds_up(std::execution::seq));
    STATIC_EXPECT(adds_up(std::execution::unseq));
    STATIC_EXPECT(adds_up(std::execution::par));
    STATIC_EXPECT(adds_up(std::execution::par_unseq));
  };

  tag("fn:fluxion::sum") / "a policy comes first and is only for tables"_test = [] {
    STATIC_EXPECT(sums<double, std::execution::parallel_policy, Table<3>>);
    STATIC_EXPECT(sums<double, std::execution::sequenced_policy, Table<1>>);
    STATIC_EXPECT(!sums<double, int, Table<3>>);
    STATIC_EXPECT(!sums<double, Table<3>, std::execution::parallel_policy>);
    STATIC_EXPECT(!sums<Expr, std::execution::parallel_policy, Vec<3>>);
    STATIC_EXPECT(!sums<double, std::execution::parallel_policy, Table<2, 3>>);
  };
};

const suite<"indexed_constexpr_policy_dot"> policy_dot_suite = [] {
  tag("fn:fluxion::dot") / "a policy comes first and is only for two tables of one size"_test = [] {
    STATIC_EXPECT(dots_with_policy<double, std::execution::parallel_unsequenced_policy, Table<3>, Table<3>>);
    STATIC_EXPECT(!dots_with_policy<double, int, Table<3>, Table<3>>);
    STATIC_EXPECT(!dots_with_policy<Expr, std::execution::parallel_policy, Vec<3>, Table<3>>);
    STATIC_EXPECT(!dots_with_policy<Expr, std::execution::parallel_policy, Table<3>, Vec<3>>);
    STATIC_EXPECT(!dots_with_policy<double, std::execution::parallel_policy, Table<3>, Table<2>>);
  };
};

const suite<"indexed_constexpr_subscripts"> subscripts_suite = [] {
  tag("fn:fluxion::Table::operator()") / "an index gives an expression and integers give a number"_test = [] {
    STATIC_EXPECT(selects<Expr, Table<3>, Index>);
    STATIC_EXPECT(selects<double, Table<3>, int>);
    STATIC_EXPECT(selects<Expr, Table<2, 3>, Index, Index>);
    STATIC_EXPECT(selects<Expr, Table<2, 3>, Index, int>);
    STATIC_EXPECT(selects<Expr, Table<2, 3>, std::size_t, Index>);
    STATIC_EXPECT(selects<double, Table<2, 3>, int, std::size_t>);
  };

  tag("fn:fluxion::Table::operator()") / "the number of subscripts has to match"_test = [] {
    STATIC_EXPECT(!subscripted<Table<3>, Index, Index>);
    STATIC_EXPECT(!subscripted<Table<2, 3>, Index>);
    STATIC_EXPECT(!subscripted<Table<2, 3>, int>);
  };
};

const suite<"indexed_constexpr_components"> components_suite = [] {
  tag("fn:fluxion::Vec::operator()") / "a component is an expression"_test = [] {
    STATIC_EXPECT(selects<Expr, Vec<3>, Index>);
    STATIC_EXPECT(selects<Expr, Vec<3>, int>);
    STATIC_EXPECT(!subscripted<Vec<3>, double>);
    STATIC_EXPECT(!subscripted<Vec<3>, Expr>);
    STATIC_EXPECT(!subscripted<Vec<3>, Unrolled>);
  };

  tag("fn:fluxion::Mat::operator()") / "an entry is an expression"_test = [] {
    STATIC_EXPECT(selects<Expr, Mat<2, 3>, Index, Index>);
    STATIC_EXPECT(selects<Expr, Mat<2, 3>, int, Index>);
    STATIC_EXPECT(selects<Expr, Mat<2, 3>, int, int>);
    STATIC_EXPECT(!subscripted<Mat<2, 3>, Index>);
  };
};

const suite<"indexed_constexpr_types"> indexed_types_suite = [] {
  tag("fn:fluxion::Index::Index") / "only a lambda receives an index"_test = [] {
    STATIC_EXPECT(!std::default_initializable<Index>);
    STATIC_EXPECT(!std::default_initializable<Unrolled>);
    STATIC_EXPECT(std::is_trivially_copyable_v<Index>);
  };

  tag("fn:fluxion::Vec::Vec") / "a table converts only explicitly and with the same size"_test = [] {
    STATIC_EXPECT(std::constructible_from<Vec<3>, const Table<3> &>);
    STATIC_EXPECT(!std::convertible_to<const Table<3> &, Vec<3>>);
    STATIC_EXPECT(!std::constructible_from<Vec<3>, const Table<2> &>);
    STATIC_EXPECT(std::is_trivially_copyable_v<Vec<3>>);
  };

  tag("fn:fluxion::Mat::Mat") / "a table of the same shape makes a matrix"_test = [] {
    STATIC_EXPECT(std::constructible_from<Mat<2, 3>, const Table<2, 3> &>);
    STATIC_EXPECT(!std::constructible_from<Mat<3, 2>, const Table<2, 3> &>);
  };
};

// A formula refers to its tables, so a temporary one would be gone before the formula is used
const suite<"indexed_constexpr_temporaries"> temporaries_suite = [] {
  tag("fn:fluxion::Vec::Vec") / "a temporary table does not make a vector"_test = [] {
    STATIC_EXPECT(!std::constructible_from<Vec<3>, Table<3>>);
    STATIC_EXPECT(!std::constructible_from<Vec<3>, const Table<3>>);
    STATIC_EXPECT(!made_from_entries<Vec<3>>);
    STATIC_EXPECT(made_from_entries<Table<3>>);
  };

  tag("fn:fluxion::Mat::Mat") / "a temporary table does not make a matrix"_test = [] {
    STATIC_EXPECT(!std::constructible_from<Mat<2, 3>, Table<2, 3>>);
    STATIC_EXPECT(!made_from_rows<Mat<2, 3>>);
    STATIC_EXPECT(made_from_rows<Table<2, 3>>);
  };
};

const suite<"indexed_constexpr_temporary_operands"> temporary_operands_suite = [] {
  tag("fn:fluxion::Table::operator()") / "a temporary table gives its entries but no expression"_test = [] {
    STATIC_EXPECT(!std::invocable<Table<3>, Index>);
    STATIC_EXPECT(!std::invocable<Table<2, 3>, int, Index>);
    STATIC_EXPECT(std::invocable<Table<3> &, Index>);
    STATIC_EXPECT(std::invocable<Table<3>, int>);
  };

  tag("fn:fluxion::dot") / "a temporary table is not multiplied with a vector"_test = [] {
    STATIC_EXPECT(!dots_with_temporary<Vec<3>, Table<3>>);
    STATIC_EXPECT(!dots_with_temporary<const Table<3>, Vec<3>>);
    STATIC_EXPECT(!dots_with_entries<Vec<3>>);
    STATIC_EXPECT(dots_with_temporary<Vec<3>, const Table<3> &>);
    STATIC_EXPECT(dots_with_temporary<Table<3>, Table<3>>);
  };
};

const suite<"indexed_constexpr_sums"> sums_suite = [] {
  tag("fn:fluxion::sum") / "a sum runs over one or two indices"_test = [] {
    STATIC_EXPECT(sums<Expr, Index, Expr>);
    STATIC_EXPECT(sums<Expr, Index, Index, Expr>);
    STATIC_EXPECT(sums<Expr, Unrolled, Expr>);
    STATIC_EXPECT(sums<Expr, Vec<3>>);
  };

  // A number has no subscript, so such a sum would always be a mistake
  tag("fn:fluxion::sum") / "the term is an expression"_test = [] {
    STATIC_EXPECT(!sums<Expr, Index, int>);
    STATIC_EXPECT(!sums<Expr, Index, double>);
    STATIC_EXPECT(!sums<Expr, Index, Vec<3>>);
    STATIC_EXPECT(!sums<Expr, Expr>);
  };
};

const suite<"indexed_constexpr_products"> products_suite = [] {
  tag("fn:fluxion::prod") / "a product runs over an index"_test = [] {
    STATIC_EXPECT(multiplied<Index, Expr>);
    STATIC_EXPECT(multiplied<Unrolled, Expr>);
  };

  tag("fn:fluxion::vec") / "a component is an expression or a number"_test = [] {
    STATIC_EXPECT(builds_vector<Index, Expr>);
    STATIC_EXPECT(builds_vector<Index, int>);
    STATIC_EXPECT(builds_vector<Unrolled, Expr>);
    STATIC_EXPECT(!builds_vector<int, Expr>);
  };
};

const suite<"indexed_constexpr_dot"> dot_suite = [] {
  tag("fn:fluxion::dot") / "a vector makes the result an expression"_test = [] {
    STATIC_EXPECT(dots<Expr, Vec<3>, Vec<3>>);
    STATIC_EXPECT(dots<Expr, Vec<3>, Table<3>>);
    STATIC_EXPECT(dots<Expr, Table<3>, Vec<3>>);
    STATIC_EXPECT(dots<double, Table<3>, Table<3>>);
  };

  tag("fn:fluxion::dot") / "different sizes are rejected"_test = [] {
    STATIC_EXPECT(!dots<Expr, Vec<3>, Vec<2>>);
    STATIC_EXPECT(!dots<Expr, Vec<3>, Table<2>>);
    STATIC_EXPECT(!dots<double, Table<3>, Table<2>>);
  };
};
}// namespace

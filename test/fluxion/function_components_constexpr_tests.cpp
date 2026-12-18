#include <boost/ut.hpp>

#include <fluxion/derivative.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/functions.hpp>
#include <fluxion/indexed.hpp>

#include <concepts>
#include <type_traits>

#include "../static_expect.hpp"

// These tests check which functions over components can be called, without calling one.
namespace function_components_tests {
using fluxion::Expr;
using fluxion::Index;
using fluxion::Mat;
using fluxion::Table;
using fluxion::Vec;

constexpr Table<3> covolume{ 1, 2, 4 };

using Mixture =
  decltype(fluxion::function([](Expr time, Vec<3> x, Index row) { return time * sum(row, x(row) * covolume(row)); }));
using Slopes = decltype(fluxion::function([](Expr time, Vec<3> x) { return gradient(time * dot(x, x), x); }));
using Curvature = decltype(fluxion::function([](Vec<3> x) { return hessian(dot(x, x), x); }));
using Form = decltype(fluxion::function(
  [](Mat<2, 3> map, Vec<3> x, Index row, Index col) { return sum(row, col, map(row, col) * x(col)); }));
// The indices may stand anywhere
using Scalar =
  decltype(fluxion::function([](Index row, Expr x, const Index &, Expr y) { return x * sum(row, covolume(row) * y); }));
using Rates =
  decltype(fluxion::function([](Expr time, Index row) { return fluxion::vec<3>(row, exp(-covolume(row) / time)); }));

template<class Function, class... Args> constexpr bool rejects = !std::invocable<const Function &, const Args &...>;

template<class Result, class Function, class... Args>
constexpr bool gives = std::same_as<std::invoke_result_t<const Function &, const Args &...>, Result>;

// Lambdas, for the rules that function() checks
constexpr auto valid = [](const Vec<3> &x, Mat<3, 3> map, Index row) { return x(row) * map(0, row); };
constexpr auto only_indices = [](Index row, Index col) { return sum(row, covolume(row)) * sum(col, covolume(col)); };
constexpr auto no_parameters = [] { return Expr{ 1 }; };
constexpr auto takes_table = [](const Table<3> &table, Index row) { return sum(row, table(row)); };
constexpr auto takes_number = [](double x, Index row) { return x * sum(row, covolume(row)); };
constexpr auto returns_table = [](Expr) { return covolume; };
}// namespace function_components_tests

namespace {
using namespace boost::ut;
using namespace function_components_tests;

const suite<"function_components_constexpr_calls"> calls_suite = [] {
  tag("fn:fluxion::Function::operator()") / "an index is not an argument"_test = [] {
    STATIC_EXPECT(gives<double, Scalar, double, double>);
    STATIC_EXPECT(gives<Expr, Scalar, Expr, int>);
    STATIC_EXPECT(rejects<Scalar, double>);
    STATIC_EXPECT(rejects<Scalar, Expr, Expr, Index>);
    STATIC_EXPECT(rejects<Mixture, Expr, Vec<3>, Index>);
  };

  tag("fn:fluxion::Function::operator()") / "a vector takes a vector or a table of its size"_test = [] {
    STATIC_EXPECT(gives<Expr, Mixture, Expr, Vec<3>>);
    STATIC_EXPECT(gives<Expr, Mixture, double, Vec<3>>);
    STATIC_EXPECT(gives<Expr, Mixture, Expr, Table<3>>);
    STATIC_EXPECT(rejects<Mixture, Expr, Vec<2>>);
    STATIC_EXPECT(rejects<Mixture, Expr, Table<2>>);
    STATIC_EXPECT(rejects<Mixture, Expr, Expr>);
    STATIC_EXPECT(rejects<Mixture, Vec<3>, Vec<3>>);
  };
};

const suite<"function_components_constexpr_matrices"> matrices_suite = [] {
  tag("fn:fluxion::Function::operator()") / "a matrix takes a matrix or a table of its shape"_test = [] {
    STATIC_EXPECT(gives<Expr, Form, Mat<2, 3>, Vec<3>>);
    STATIC_EXPECT(gives<Expr, Form, Table<2, 3>, Vec<3>>);
    STATIC_EXPECT(rejects<Form, Mat<3, 2>, Vec<3>>);
    STATIC_EXPECT(rejects<Form, Table<3>, Vec<3>>);
  };
};

const suite<"function_components_constexpr_temporaries"> temporaries_suite = [] {
  tag("fn:fluxion::Function::operator()") / "a temporary table cannot be inserted"_test = [] {
    STATIC_EXPECT(!std::invocable<const Mixture &, Expr, Table<3>>);
    STATIC_EXPECT(!std::invocable<const Mixture &, const Expr &, const Table<3>>);
    STATIC_EXPECT(!std::invocable<const Form &, Table<2, 3>, Vec<3> &>);
    STATIC_EXPECT(std::invocable<const Mixture &, Expr, Table<3> &>);
    STATIC_EXPECT(std::invocable<const Form &, const Table<2, 3> &, Vec<3>>);
  };
};

const suite<"function_components_constexpr_results"> results_suite = [] {
  tag("fn:fluxion::Function::operator()") / "a call with symbols returns what the lambda returns"_test = [] {
    STATIC_EXPECT(gives<Vec<3>, Slopes, Expr, Vec<3>>);
    STATIC_EXPECT(gives<Vec<3>, Slopes, Expr, Table<3>>);
    STATIC_EXPECT(gives<Mat<3, 3>, Curvature, Vec<3>>);
    STATIC_EXPECT(gives<Vec<3>, Rates, Expr>);
  };

  tag("fn:fluxion::Function::operator()") / "a number is not a vector"_test = [] {
    STATIC_EXPECT(rejects<Mixture, double, double>);
    STATIC_EXPECT(rejects<Curvature, double>);
  };
};

// Breaking a rule is a static_assert in Function, so the tests check its condition
const suite<"function_components_constexpr_rules"> rules_suite = [] {
  using namespace fluxion::detail;

  tag("fn:fluxion::function") / "vectors, matrices and indices are parameters of a formula"_test = [] {
    STATIC_EXPECT(takes_symbols<decltype(valid)>);
    STATIC_EXPECT(takes_arguments<decltype(valid), 2>);
    STATIC_EXPECT(returns_formula<decltype(valid)>);
    STATIC_EXPECT(!takes_only_indices<decltype(valid)>);
  };

  tag("fn:fluxion::function") / "a lambda with nothing but indices is recognized"_test = [] {
    STATIC_EXPECT(takes_only_indices<decltype(only_indices)>);
    STATIC_EXPECT(!takes_only_indices<decltype(no_parameters)>);
  };

  tag("fn:fluxion::function") / "other parameters are rejected"_test = [] {
    STATIC_EXPECT(!takes_symbols<decltype(takes_table)>);
    STATIC_EXPECT(!takes_symbols<decltype(takes_number)>);
  };

  tag("fn:fluxion::function")
    / "other results are rejected"_test = [] { STATIC_EXPECT(!returns_formula<decltype(returns_table)>); };
};
}// namespace

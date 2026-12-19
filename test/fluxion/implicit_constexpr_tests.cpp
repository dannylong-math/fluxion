#include <boost/ut.hpp>

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/implicit.hpp>
#include <fluxion/indexed.hpp>

#include <concepts>
#include <limits>
#include <utility>

#include "../static_expect.hpp"

// These tests check which calls of implicit compile and what they return, without calling one.
namespace implicit_tests {
using fluxion::Expr;
using fluxion::Index;
using fluxion::Mat;
using fluxion::SolverOptions;
using fluxion::Table;
using fluxion::Vec;

// Lambdas, for the rules that the concepts check
constexpr auto cubic = [](Expr y, Expr x) { return y * y * y + y - x; };
constexpr auto returns_number = [](Expr, Expr) { return 1; };
constexpr auto relaxation = [](Vec<3> y, Expr time, Index row) { return fluxion::vec<3>(row, y(row) - time); };
constexpr auto indexed_first = [](Index row, const Vec<3> &y, Vec<2> rates) {
  return fluxion::vec<3>(row, y(row) - rates(0));
};
constexpr auto too_short = [](Vec<3> y, Index row) { return fluxion::vec<2>(row, y(row)); };
constexpr auto collapses = [](Vec<3> y) { return y(0); };
constexpr auto spreads = [](Expr y, Index row) { return fluxion::vec<3>(row, y); };
constexpr auto matrix = [](Mat<2, 2> y, Expr) { return y; };
constexpr auto no_unknown = [] { return Expr{ 1 }; };
constexpr auto generic = [](auto y) { return y; };

constexpr auto balance = fluxion::function(cubic);
constexpr auto number_balance = fluxion::function(returns_number);
constexpr auto system = fluxion::function(relaxation);
constexpr auto indexed_system = fluxion::function(indexed_first);
constexpr auto short_system = fluxion::function(too_short);
constexpr auto collapsed_system = fluxion::function(collapses);
constexpr auto spread_balance = fluxion::function(spreads);
constexpr auto matrix_balance = fluxion::function(matrix);

using Balance = decltype(balance);
using System = decltype(system);

template<class Residual, class... Args>
constexpr bool solves = requires { fluxion::implicit(std::declval<const Residual &>(), std::declval<Args>()...); };

template<class Residual, class... Args> constexpr bool rejects = !solves<Residual, Args...>;

template<class Result, class Residual, class... Args>
constexpr bool gives = requires {
  { fluxion::implicit(std::declval<const Residual &>(), std::declval<Args>()...) } -> std::same_as<Result>;
};

template<SolverOptions Settings, class Result, class Residual, class... Args>
constexpr bool gives_with = requires {
  { fluxion::implicit<Settings>(std::declval<const Residual &>(), std::declval<Args>()...) } -> std::same_as<Result>;
};

// Taking the address instantiates the body, and with it the static_assert on the settings,
// which a requires-expression does not see
template<SolverOptions Settings>
constexpr bool balance_compiles = [] {
  Expr (*const solver)(const Balance &, const Expr &, const Expr &) = &fluxion::implicit<Settings>;
  static_cast<void>(solver);
  return true;
}();

template<SolverOptions Settings>
constexpr bool system_compiles = [] {
  Vec<3> (*const solver)(const System &, const Table<3> &, const Expr &) = &fluxion::implicit<Settings>;
  static_cast<void>(solver);
  return true;
}();

constexpr SolverOptions single_step{ .iterations = 1 };
constexpr SolverOptions patient{ .iterations = 200 };
constexpr SolverOptions strict{ .tolerance = 1.0e-12 };
constexpr SolverOptions loosest{ .tolerance = 1.0 - (std::numeric_limits<double>::epsilon() / 2) };
constexpr SolverOptions tightest{ .tolerance = std::numeric_limits<double>::denorm_min() };
constexpr SolverOptions unit_scale{ .scale = 1.0 };
constexpr SolverOptions largest_scale{ .scale = std::numeric_limits<double>::max() };
}// namespace implicit_tests

namespace {
using namespace boost::ut;
using namespace implicit_tests;

const suite<"implicit_constexpr_scalar"> scalar_suite = [] {
  tag("fn:fluxion::implicit") / "an expression unknown gives an expression"_test = [] {
    STATIC_EXPECT(gives<Expr, Balance, Expr, Expr>);
    STATIC_EXPECT(gives<Expr, Balance, double, Expr>);
    STATIC_EXPECT(gives<Expr, Balance, int, double>);
    STATIC_EXPECT(gives<Expr, Balance, float, int>);
    STATIC_EXPECT(gives<Expr, decltype(number_balance), double, Expr>);
  };

  tag("fn:fluxion::implicit") / "the guess of an expression is a number or an expression"_test = [] {
    STATIC_EXPECT(rejects<Balance, Vec<1>, Expr>);
    STATIC_EXPECT(rejects<Balance, const Table<1> &, Expr>);
    STATIC_EXPECT(rejects<Balance, Expr, Vec<1>>);
  };

  tag("fn:fluxion::implicit") / "the parameters follow the guess, one for each"_test = [] {
    STATIC_EXPECT(rejects<Balance>);
    STATIC_EXPECT(rejects<Balance, double>);
    STATIC_EXPECT(rejects<Balance, double, Expr, Expr>);
  };
};

const suite<"implicit_constexpr_system"> system_suite = [] {
  tag("fn:fluxion::implicit") / "a vector unknown gives a vector of its size"_test = [] {
    STATIC_EXPECT(gives<Vec<3>, System, Vec<3>, Expr>);
    STATIC_EXPECT(gives<Vec<3>, System, const Table<3> &, double>);
    STATIC_EXPECT(gives<Vec<3>, System, Table<3> &, Expr>);
    STATIC_EXPECT(gives<Vec<3>, decltype(indexed_system), Vec<3>, Vec<2>>);
    STATIC_EXPECT(gives<Vec<3>, decltype(indexed_system), const Table<3> &, const Table<2> &>);
  };

  tag("fn:fluxion::implicit") / "the guess of a vector is a vector or a table of its size"_test = [] {
    STATIC_EXPECT(rejects<System, Vec<2>, Expr>);
    STATIC_EXPECT(rejects<System, const Table<2> &, Expr>);
    STATIC_EXPECT(rejects<System, const Table<3, 1> &, Expr>);
    STATIC_EXPECT(rejects<System, double, Expr>);
    STATIC_EXPECT(rejects<System, Expr, Expr>);
    STATIC_EXPECT(rejects<decltype(indexed_system), Vec<3>, Vec<3>>);
  };
};

const suite<"implicit_constexpr_temporaries"> temporaries_suite = [] {
  tag("fn:fluxion::implicit") / "a temporary table is neither a guess nor a parameter"_test = [] {
    STATIC_EXPECT(rejects<System, Table<3>, Expr>);
    STATIC_EXPECT(rejects<System, const Table<3>, Expr>);
    STATIC_EXPECT(rejects<decltype(indexed_system), Vec<3>, Table<2>>);
    STATIC_EXPECT(rejects<decltype(indexed_system), const Table<3> &, Table<2>>);
    STATIC_EXPECT(solves<System, const Table<3> &, Expr>);
    STATIC_EXPECT(solves<decltype(indexed_system), Vec<3>, const Table<2> &>);
  };
};

const suite<"implicit_constexpr_residuals"> residuals_suite = [] {
  tag("fn:fluxion::implicit") / "the residual returns one equation for each component"_test = [] {
    STATIC_EXPECT(rejects<decltype(short_system), Vec<3>>);
    STATIC_EXPECT(rejects<decltype(collapsed_system), Vec<3>>);
    STATIC_EXPECT(rejects<decltype(spread_balance), Expr>);
  };

  tag("fn:fluxion::implicit") / "the unknown is an expression or a vector"_test = [] {
    STATIC_EXPECT(rejects<decltype(matrix_balance), Mat<2, 2>, Expr>);
    STATIC_EXPECT(rejects<decltype(matrix_balance), const Table<2, 2> &, Expr>);
  };

  tag("fn:fluxion::implicit") / "the residual is a function"_test = [] {
    STATIC_EXPECT(rejects<decltype(cubic), double, Expr>);
    STATIC_EXPECT(rejects<decltype(relaxation), Vec<3>, Expr>);
  };
};

const suite<"implicit_constexpr_rules"> rules_suite = [] {
  using namespace fluxion::detail;

  tag("fn:fluxion::detail::UnknownOf") / tag("fn:fluxion::detail::FirstType")
    / "the unknown is the first argument, not counting indices"_test = [] {
    STATIC_EXPECT(std::same_as<UnknownOf<decltype(cubic)>, Expr>);
    STATIC_EXPECT(std::same_as<UnknownOf<decltype(relaxation)>, Vec<3>>);
    STATIC_EXPECT(std::same_as<UnknownOf<decltype(indexed_first)>, Vec<3>>);
    STATIC_EXPECT(std::same_as<UnknownOf<decltype(no_unknown)>, void>);
    STATIC_EXPECT(std::same_as<FirstType<TypeList<>>::type, void>);
    STATIC_EXPECT(std::same_as<FirstType<TypeList<Mat<2, 2>, Expr>>::type, Mat<2, 2>>);
  };
};

const suite<"implicit_constexpr_unknowns"> unknowns_suite = [] {
  using namespace fluxion::detail;

  tag("fn:fluxion::detail::unknown") / "an unknown is an expression or a vector"_test = [] {
    STATIC_EXPECT(unknown<Expr>);
    STATIC_EXPECT(unknown<Vec<1>>);
    STATIC_EXPECT(!unknown<Mat<2, 2>>);
    STATIC_EXPECT(!unknown<Table<3>>);
    STATIC_EXPECT(!unknown<double>);
    STATIC_EXPECT(!unknown<Index>);
    STATIC_EXPECT(!unknown<void>);
  };
};

const suite<"implicit_constexpr_residual_lambdas"> residual_lambdas_suite = [] {
  using namespace fluxion::detail;

  tag("fn:fluxion::detail::residual_lambda") / "a residual lambda keeps the kind and size of its unknown"_test = [] {
    STATIC_EXPECT(residual_lambda<decltype(cubic)>);
    STATIC_EXPECT(residual_lambda<decltype(returns_number)>);
    STATIC_EXPECT(residual_lambda<decltype(relaxation)>);
    STATIC_EXPECT(residual_lambda<decltype(indexed_first)>);
    STATIC_EXPECT(!residual_lambda<decltype(too_short)>);
    STATIC_EXPECT(!residual_lambda<decltype(collapses)>);
    STATIC_EXPECT(!residual_lambda<decltype(spreads)>);
    STATIC_EXPECT(!residual_lambda<decltype(matrix)>);
    STATIC_EXPECT(!residual_lambda<decltype(no_unknown)>);
    STATIC_EXPECT(!residual_lambda<decltype(generic)>);
  };
};

const suite<"implicit_constexpr_solvable"> solvable_suite = [] {
  using namespace fluxion::detail;

  tag("fn:fluxion::detail::solvable") / "the guess and parameters fit the arguments in order"_test = [] {
    STATIC_EXPECT(solvable<decltype(cubic), int, Expr>);
    STATIC_EXPECT(solvable<decltype(relaxation), Table<3>, double>);
    STATIC_EXPECT(!solvable<decltype(relaxation), Expr, Vec<3>>);
    STATIC_EXPECT(!solvable<decltype(cubic), Expr>);
    STATIC_EXPECT(!solvable<decltype(too_short), Vec<3>>);
    STATIC_EXPECT(!solvable<decltype(generic), Expr>);
  };
};

const suite<"implicit_constexpr_settings"> settings_suite = [] {
  tag("fn:fluxion::SolverOptions") / "the defaults are valid settings"_test = [] {
    STATIC_EXPECT(SolverOptions{}.iterations == fluxion::detail::default_iterations);
    STATIC_EXPECT(SolverOptions{}.iterations > 0);
    STATIC_EXPECT(SolverOptions{}.tolerance == 0.0);
    STATIC_EXPECT(SolverOptions{}.scale == 0.0);
    STATIC_EXPECT(loosest.tolerance < 1.0);
    STATIC_EXPECT(tightest.tolerance > 0.0);
  };

  tag("fn:fluxion::SolverOptions") / "a scale leaves the other settings at their defaults"_test = [] {
    STATIC_EXPECT(unit_scale.scale == 1.0);
    STATIC_EXPECT(unit_scale.tolerance == SolverOptions{}.tolerance);
    STATIC_EXPECT(unit_scale.iterations == SolverOptions{}.iterations);
  };

  tag("fn:fluxion::implicit") / "settings do not change what a call gives"_test = [] {
    STATIC_EXPECT(gives_with<patient, Expr, Balance, double, Expr>);
    STATIC_EXPECT(gives_with<strict, Vec<3>, System, Vec<3>, Expr>);
    STATIC_EXPECT(!gives_with<patient, Expr, Balance, Vec<1>, Expr>);
  };
};

const suite<"implicit_constexpr_valid_settings"> valid_settings_suite = [] {
  tag("fn:fluxion::implicit") / "settings within their range pass the check"_test = [] {
    STATIC_EXPECT(balance_compiles<SolverOptions{}>);
    STATIC_EXPECT(balance_compiles<single_step>);
    STATIC_EXPECT(balance_compiles<strict>);
    STATIC_EXPECT(balance_compiles<loosest>);
    STATIC_EXPECT(balance_compiles<tightest>);
    STATIC_EXPECT(balance_compiles<unit_scale>);
    STATIC_EXPECT(balance_compiles<largest_scale>);
    STATIC_EXPECT(system_compiles<single_step>);
    STATIC_EXPECT(system_compiles<loosest>);
    STATIC_EXPECT(system_compiles<unit_scale>);
  };
};
}// namespace

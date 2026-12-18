#include <boost/ut.hpp>

#include <fluxion/expr.hpp>
#include <fluxion/number.hpp>

#include <concepts>
#include <type_traits>
#include <utility>

#include "../static_expect.hpp"

// These tests check which operators compile, without calling one.
namespace expr_tests {
// All four compound assignments compile and return the target
template<class Target, class Value>
concept assigns = requires(Value value) {
  { std::declval<Target>() += value } -> std::same_as<Target>;
  { std::declval<Target>() -= value } -> std::same_as<Target>;
  { std::declval<Target>() *= value } -> std::same_as<Target>;
  { std::declval<Target>() /= value } -> std::same_as<Target>;
};

// None of them compiles
template<class Target, class Value>
concept rejects = !requires(Value value) { std::declval<Target>() += value; }
                  && !requires(Value value) { std::declval<Target>() -= value; }
                  && !requires(Value value) { std::declval<Target>() *= value; }
                  && !requires(Value value) { std::declval<Target>() /= value; };
}// namespace expr_tests

namespace {
using namespace boost::ut;
using expr_tests::assigns;
using expr_tests::rejects;
using fluxion::Expr;
using fluxion::Number;

const suite<"expr_constexpr"> expr_constexpr_suite = [] {
  // A constant can then be a constexpr variable, and a lambda can take an Expr by value
  tag("fn:fluxion::Expr::Expr") / "an expression owns nothing"_test = [] {
    STATIC_EXPECT(std::is_trivially_copyable_v<Expr>);
    STATIC_EXPECT(std::is_trivially_destructible_v<Expr>);
  };

  tag("fn:fluxion::Expr::Expr") / "a number converts only explicitly"_test = [] {
    STATIC_EXPECT(std::constructible_from<Expr, int>);
    STATIC_EXPECT(std::constructible_from<Expr, Number>);
    STATIC_EXPECT(!std::convertible_to<int, Expr>);
    STATIC_EXPECT(!std::convertible_to<double, Expr>);
    STATIC_EXPECT(!std::convertible_to<Number, Expr>);
  };
};

const suite<"expr_constexpr_assignment"> expr_assignment_suite = [] {
  tag("fn:fluxion::Expr::operator+=") / tag("fn:fluxion::Expr::operator-=") / tag("fn:fluxion::Expr::operator*=")
    / tag("fn:fluxion::Expr::operator/=") / "compound assignment takes an expression or a number"_test = [] {
    STATIC_EXPECT(assigns<Expr &, Expr>);
    STATIC_EXPECT(assigns<Expr &, int>);
    STATIC_EXPECT(assigns<Expr &, double>);
    STATIC_EXPECT(assigns<Expr &, Number>);
    STATIC_EXPECT(rejects<Expr &, bool>);
    STATIC_EXPECT(rejects<Expr &, const char *>);
  };

  tag("fn:fluxion::Expr::operator+=") / tag("fn:fluxion::Expr::operator-=") / tag("fn:fluxion::Expr::operator*=")
    / tag("fn:fluxion::Expr::operator/=") / "compound assignment needs an expression that can change"_test = [] {
    STATIC_EXPECT(rejects<const Expr &, Expr>);
    STATIC_EXPECT(rejects<Expr, Expr>);
    STATIC_EXPECT(rejects<int &, Expr>);
    STATIC_EXPECT(rejects<double &, Expr>);
  };
};
}// namespace

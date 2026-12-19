#include <boost/ut.hpp>

#include <fluxion/execution.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/indexed.hpp>

#include <concepts>
#include <cstddef>
#include <execution>

#include "../static_expect.hpp"

namespace execution_tests {
using fluxion::Expr;
using fluxion::Table;
using fluxion::Vec;

constexpr Table<3> covolume{ 1, 2.5, 4 };
constexpr Table<3> feed{ 0.5, 0.25, 0.25 };
constexpr double total_covolume = 7.5;
constexpr double feed_covolume = 2.125;

// Enough entries for std::reduce to group the additions, with some left over
constexpr std::size_t ones_size = 13;
constexpr double ones_sum = 13.0;
constexpr Table<ones_size> ones{ [](std::size_t) { return 1; } };

// Inexact entries whose sum depends on the order, see indexed_constexpr_tests.cpp
constexpr Table<8> cancelling{ 0.1, 0.7, 1e16, 0.3, -1e16, 0.9, 0.11, 0.13 };
constexpr Table<8> eight_ones{ [](std::size_t) { return 1; } };

template<class Result, class... Args>
concept sums = requires(const Args &...args) {
  { sum(args...) } -> std::same_as<Result>;
};

template<class Result, class Policy, class Lhs, class Rhs>
concept dots_with_policy = requires(const Policy &policy, const Lhs &lhs, const Rhs &rhs) {
  { dot(policy, lhs, rhs) } -> std::same_as<Result>;
};

// While compiling, a policy has no effect, so every policy gives the same sums there
template<class Policy> constexpr bool adds_up(const Policy &policy)
{
  return sum(policy, covolume) == total_covolume && dot(policy, feed, covolume) == feed_covolume
         && sum(policy, ones) == ones_sum && dot(policy, ones, ones) == ones_sum;
}
}// namespace execution_tests

namespace {
using namespace boost::ut;
using namespace execution_tests;

const suite<"execution_constexpr_policies"> policies_suite = [] {
  tag("fn:fluxion::sum") / tag("fn:fluxion::dot") / "a policy has no effect while compiling"_test = [] {
    STATIC_EXPECT(adds_up(std::execution::seq));
    STATIC_EXPECT(adds_up(std::execution::unseq));
    STATIC_EXPECT(adds_up(std::execution::par));
    STATIC_EXPECT(adds_up(std::execution::par_unseq));
  };

  tag("fn:fluxion::sum") / tag("fn:fluxion::dot") / "while compiling, the result is that without a policy"_test = [] {
    // Constants, also in the relaxed tests: at run time, the order of the additions is unspecified
    constexpr double with_policy = sum(std::execution::par, cancelling);
    constexpr double product_with_policy = dot(std::execution::par_unseq, cancelling, eight_ones);
    STATIC_EXPECT(with_policy == sum(cancelling));
    STATIC_EXPECT(product_with_policy == dot(cancelling, eight_ones));
  };
};

const suite<"execution_constexpr_policy_arguments"> policy_arguments_suite = [] {
  tag("fn:fluxion::sum") / "a policy comes first and is only for tables"_test = [] {
    STATIC_EXPECT(sums<double, std::execution::parallel_policy, Table<3>>);
    STATIC_EXPECT(sums<double, std::execution::sequenced_policy, Table<1>>);
    STATIC_EXPECT(!sums<double, int, Table<3>>);
    STATIC_EXPECT(!sums<double, Table<3>, std::execution::parallel_policy>);
    STATIC_EXPECT(!sums<Expr, std::execution::parallel_policy, Vec<3>>);
    STATIC_EXPECT(!sums<double, std::execution::parallel_policy, Table<2, 3>>);
  };
};

const suite<"execution_constexpr_policy_dot"> policy_dot_suite = [] {
  tag("fn:fluxion::dot") / "a policy comes first and is only for two tables of one size"_test = [] {
    STATIC_EXPECT(dots_with_policy<double, std::execution::parallel_unsequenced_policy, Table<3>, Table<3>>);
    STATIC_EXPECT(!dots_with_policy<double, int, Table<3>, Table<3>>);
    STATIC_EXPECT(!dots_with_policy<Expr, std::execution::parallel_policy, Vec<3>, Table<3>>);
    STATIC_EXPECT(!dots_with_policy<Expr, std::execution::parallel_policy, Table<3>, Vec<3>>);
    STATIC_EXPECT(!dots_with_policy<double, std::execution::parallel_policy, Table<3>, Table<2>>);
  };
};
}// namespace

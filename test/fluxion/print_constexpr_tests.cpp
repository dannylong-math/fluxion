#include <boost/ut.hpp>

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/indexed.hpp>
#include <fluxion/options.hpp>
#include <fluxion/print.hpp>

#include <string_view>

#include "../static_expect.hpp"

// These tests check which calls compile, without making one.
namespace print_tests {
using fluxion::Expr;

constexpr auto product = fluxion::function([](Expr lhs, Expr rhs) { return lhs * rhs; });
using Product = decltype(product);
constexpr fluxion::Options small_options{ .scratch_limit = 1024 };
using SmallProduct = decltype(fluxion::function<small_options>([](Expr x) { return x * x; }));
using WithIndex = decltype(fluxion::function([](fluxion::Vec<3> x, fluxion::Index row) { return sum(row, x(row)); }));

template<class... Args>
concept printable = requires(const Args &...args) { fluxion::to_string(args...); };
}// namespace print_tests

namespace {
using namespace boost::ut;
using namespace print_tests;

const suite<"print_constexpr"> print_constexpr_suite = [] {
  tag("fn:fluxion::to_string") / "a function prints without names or with one for each parameter"_test = [] {
    STATIC_EXPECT(printable<Product>);
    STATIC_EXPECT(printable<Product, const char *, std::string_view>);
    STATIC_EXPECT(!printable<Product, const char *>);
    STATIC_EXPECT(!printable<Product, const char *, const char *, const char *>);
    STATIC_EXPECT(!printable<Product, int, int>);
  };

  tag("fn:fluxion::to_string") / "a function with options prints too"_test = [] {
    STATIC_EXPECT(printable<SmallProduct>);
    STATIC_EXPECT(printable<SmallProduct, const char *>);
  };

  tag("fn:fluxion::to_string") / "an index has no name"_test = [] {
    STATIC_EXPECT(printable<WithIndex>);
    STATIC_EXPECT(printable<WithIndex, const char *>);
    STATIC_EXPECT(!printable<WithIndex, const char *, const char *>);
  };

  tag("fn:fluxion::to_string") / "an expression takes no names"_test = [] {
    STATIC_EXPECT(printable<Expr>);
    STATIC_EXPECT(!printable<Expr, const char *>);
  };
};
}// namespace

#include <boost/ut.hpp>

#include <fluxion/views.hpp>

#include <concepts>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

#include "../static_expect.hpp"

// These tests check which views can be made and from what, without making one.
namespace views_tests {
using fluxion::MatrixView;
using fluxion::StridedView;
using fluxion::Strides;

// Whether a View is made from Args in braces where a View is expected, as in h({ first, 3 })
template<class View, class... Args>
constexpr bool from_braces = requires(void (&take)(View), Args... args) { take({ args... }); };

// Whether view<Size> takes data as passed: a reference type is an lvalue, any other type a temporary
template<std::size_t Size, class Data>
constexpr bool views = requires(Data &&data) { fluxion::view<Size>(std::forward<Data>(data)); };

template<std::size_t Size, class Data> using ViewOf = decltype(fluxion::view<Size>(std::declval<Data>()));
}// namespace views_tests

namespace {
using namespace boost::ut;
using namespace views_tests;

const suite<"views_constexpr_constructors"> constructors_suite = [] {
  tag("fn:fluxion::StridedView::StridedView") / tag("fn:fluxion::MatrixView::MatrixView")
    / "views with strides are made only explicitly"_test = [] {
    using Block = MatrixView<const double, 3, 3, fluxion::strided>;
    STATIC_EXPECT(std::constructible_from<StridedView<const double, 3>, const double *, std::size_t>);
    STATIC_EXPECT(!from_braces<StridedView<const double, 3>, const double *, std::size_t>);
    STATIC_EXPECT(std::constructible_from<Block, const double *, Strides>);
    STATIC_EXPECT(!from_braces<Block, const double *, Strides>);
    STATIC_EXPECT(!std::convertible_to<const double *, MatrixView<const double, 3, 3>>);
  };
};

const suite<"views_constexpr_view"> view_suite = [] {
  tag("fn:fluxion::view") / "contiguous data becomes a span, and fluxion's own views are not taken"_test = [] {
    STATIC_EXPECT(std::same_as<ViewOf<3, const std::vector<double> &>, std::span<const double, 3>>);
    STATIC_EXPECT(std::same_as<ViewOf<3, std::vector<float> &>, std::span<float, 3>>);
    STATIC_EXPECT(views<3, std::vector<double>>);
    STATIC_EXPECT(!views<3, StridedView<const double, 3>>);
    STATIC_EXPECT(!views<6, MatrixView<const double, 2, 3>>);
    STATIC_EXPECT(fluxion::detail::own_view<StridedView<double, 3>>);
    STATIC_EXPECT(fluxion::detail::own_view<MatrixView<double, 2, 3, fluxion::column_major>>);
  };
};
}// namespace

#include <boost/ut.hpp>

#include <fluxion/derivative.hpp>
#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/indexed.hpp>
#include <fluxion/views.hpp>

#include <array>
#include <complex>
#include <concepts>
#include <execution>
#include <span>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#ifdef __cpp_lib_mdspan
#include <mdspan>
#endif

#include "../static_expect.hpp"
#include "simd_types.hpp"

// These tests check which calls with run-time data, which outputs of into and
// which bound arguments compile, and the types that they give, without calling one.
namespace function_data_tests {
using fluxion::Bound;
using fluxion::BoundFunction;
using fluxion::Expr;
using fluxion::Index;
using fluxion::Mat;
using fluxion::MatrixView;
using fluxion::StridedView;
using fluxion::Table;
using fluxion::Vec;

using Doubles = std::array<double, 3>;
using Floats = std::array<float, 3>;
using Rows = std::array<Doubles, 2>;
using Square = std::array<Doubles, 3>;
using Lanes = simd_tests::Doubles;

using Scalar = decltype(fluxion::function([](Expr x, Expr y) { return x * y; }));
using Pair = decltype(fluxion::function([](Vec<2> x) { return x(0); }));
using Norm = decltype(fluxion::function([](Vec<3> x) { return dot(x, x); }));
using Slopes = decltype(fluxion::function([](Vec<3> x) { return gradient(dot(x, x), x); }));
using Curvature = decltype(fluxion::function([](Vec<3> x) { return hessian(dot(x, x), x); }));
using Form = decltype(fluxion::function(
  [](Mat<2, 3> map, Vec<3> x, Index row, Index col) { return sum(row, col, map(row, col) * x(col)); }));
using Both = decltype(fluxion::function(
  [](Expr time, Vec<3> x) { return std::tuple{ time * dot(x, x), gradient(time * dot(x, x), x) }; }));
using Single = decltype(fluxion::function([](Expr time) { return std::tuple{ time * time }; }));
using Enthalpy = decltype(fluxion::function([](Vec<3> heat, Expr time, Vec<3> x) { return dot(heat, x) * time; }));

template<class Function, class... Args> constexpr bool rejects = !std::invocable<const Function &, const Args &...>;

template<class Result, class Function, class... Args>
constexpr bool gives = std::same_as<std::invoke_result_t<const Function &, const Args &...>, Result>;

// Arguments and outputs as passed: a reference type is an lvalue, any other type a temporary
template<class Function, class... Args>
constexpr bool writes =
  requires(const Function &function, Args &&...args) { function.into(std::forward<Args>(args)...); };

template<class Function, class... Args>
constexpr bool binds =
  requires(const Function &function, Args &&...args) { function.bind(std::forward<Args>(args)...); };

template<class T> constexpr bool complete = requires { sizeof(T); };

using DoubleBound = Bound<Enthalpy, Doubles>;
using IntegerBound = Bound<Enthalpy, std::array<int, 3>>;
using Parallel = std::execution::parallel_policy;
}// namespace function_data_tests

namespace {
using namespace boost::ut;
using namespace function_data_tests;

const suite<"function_data_constexpr_vectors"> vectors_suite = [] {
  tag("fn:fluxion::Function::operator()") / "a vector takes contiguous data, a strided view or a table"_test = [] {
    STATIC_EXPECT(gives<double, Norm, Doubles>);
    STATIC_EXPECT(gives<float, Norm, std::span<const float, 3>>);
    STATIC_EXPECT(gives<double, Norm, StridedView<const double, 3>>);
    STATIC_EXPECT(gives<double, Norm, Table<3>>);
    STATIC_EXPECT(gives<double, Norm, std::array<int, 3>>);
    STATIC_EXPECT(rejects<Norm, std::array<double, 2>>);
    STATIC_EXPECT(rejects<Norm, std::span<const double>>);
    STATIC_EXPECT(rejects<Norm, std::vector<double>>);
    STATIC_EXPECT(rejects<Norm, std::array<Expr, 3>>);
    STATIC_EXPECT(rejects<Scalar, Doubles, double>);
  };
};

const suite<"function_data_constexpr_matrices"> matrices_suite = [] {
  // std::array<std::array<double, 3>, 2> is also contiguous data of two elements. It is
  // meant to be a matrix of two rows, as a call returns one, and never a vector.
  tag("fn:fluxion::Function::operator()") / "a matrix takes a view, an array of rows or a table"_test = [] {
    STATIC_EXPECT(gives<double, Form, MatrixView<double, 2, 3, fluxion::column_major>, Doubles>);
    STATIC_EXPECT(gives<double, Form, MatrixView<const double, 2, 3, fluxion::strided>, Doubles>);
    STATIC_EXPECT(rejects<Form, MatrixView<const double, 3, 2>, Doubles>);
    STATIC_EXPECT(rejects<Form, std::array<double, 6>, Doubles>);
    STATIC_EXPECT(fluxion::detail::contiguous_data<Rows>);
    STATIC_EXPECT(std::same_as<fluxion::detail::Data<Rows>::symbol, Mat<2, 3>>);
    STATIC_EXPECT(gives<double, Form, Rows, Doubles>);
    STATIC_EXPECT(rejects<Pair, Rows>);
#ifdef __cpp_lib_mdspan
    STATIC_EXPECT(gives<double, Form, std::mdspan<const double, std::extents<int, 2, 3>, std::layout_left>, Doubles>);
    STATIC_EXPECT(rejects<Form, std::mdspan<const double, std::dextents<int, 2>>, Doubles>);
#endif
  };
};

const suite<"function_data_constexpr_results"> results_suite = [] {
  // A std::tuple of one formula is a std::tuple result, as one of more is, and not a single formula
  tag("fn:fluxion::Function::operator()") / "results come out by value, in the type of the call"_test = [] {
    STATIC_EXPECT(gives<Floats, Slopes, std::span<float, 3>>);
    STATIC_EXPECT(gives<Square, Curvature, Doubles>);
    STATIC_EXPECT(gives<std::tuple<double, Doubles>, Both, double, Doubles>);
    STATIC_EXPECT(gives<std::tuple<float, Floats>, Both, float, Floats>);
    STATIC_EXPECT(gives<double, Form, Rows, Floats>);
    STATIC_EXPECT(gives<float, Form, Table<2, 3>, Floats>);
    STATIC_EXPECT(gives<std::tuple<float>, Single, float>);
    STATIC_EXPECT(gives<std::tuple<Expr>, Single, Expr>);
    STATIC_EXPECT(!fluxion::detail::formula<std::tuple<Expr>>);
  };
};

const suite<"function_data_constexpr_into"> into_suite = [] {
  tag("fn:fluxion::Function::into") / "numbers and vectors are written to outputs of the number type"_test = [] {
    STATIC_EXPECT(writes<Scalar, double, double, double &>);
    STATIC_EXPECT(writes<Scalar, float, int, float &>);
    STATIC_EXPECT(!writes<Scalar, double, double, float &>);
    STATIC_EXPECT(!writes<Scalar, double, double, double>);
    STATIC_EXPECT(!writes<Scalar, double, double>);
    STATIC_EXPECT(!writes<Scalar, double, double, double &, double &>);
    STATIC_EXPECT(writes<Slopes, Doubles, std::span<double, 3>>);
    STATIC_EXPECT(writes<Slopes, Doubles, StridedView<double, 3>>);
    STATIC_EXPECT(!writes<Slopes, Doubles, Floats &>);
    STATIC_EXPECT(!writes<Slopes, Doubles, std::span<const double, 3>>);
    STATIC_EXPECT(!writes<Slopes, Doubles, std::vector<double> &>);
  };
};

const suite<"function_data_constexpr_into_matrices"> into_matrices_suite = [] {
  tag("fn:fluxion::Function::into") / "matrices and tuples are written to their outputs, in order"_test = [] {
    STATIC_EXPECT(writes<Curvature, Doubles, Square &>);
    STATIC_EXPECT(writes<Curvature, Doubles, MatrixView<double, 3, 3, fluxion::column_major>>);
    STATIC_EXPECT(!writes<Curvature, Doubles, MatrixView<const double, 3, 3>>);
    STATIC_EXPECT(writes<Both, double, Doubles, double &, Doubles &>);
    STATIC_EXPECT(!writes<Both, double, Doubles, Doubles &, double &>);
    STATIC_EXPECT(!writes<Both, double, Doubles, double &>);
    STATIC_EXPECT(writes<Single, float, float &>);
  };
};

const suite<"function_data_constexpr_bind"> bind_suite = [] {
  tag("fn:fluxion::Function::bind") / "the first arguments can be bound, and the type records them"_test = [] {
    STATIC_EXPECT(binds<Enthalpy, Doubles, double>);
    STATIC_EXPECT(binds<Enthalpy, const Table<3> &>);
    STATIC_EXPECT(!binds<Enthalpy, Table<3>>);
    STATIC_EXPECT(!binds<Enthalpy>);
    STATIC_EXPECT(!binds<Enthalpy, double>);
    STATIC_EXPECT(!complete<BoundFunction<Enthalpy, double>>);
    STATIC_EXPECT(!complete<BoundFunction<Enthalpy, Doubles, double, Doubles, double>>);
    STATIC_EXPECT(std::same_as<Bound<Enthalpy, Table<3>>, BoundFunction<Enthalpy, Table<3>>>);
    STATIC_EXPECT(std::same_as<Bound<const Enthalpy, std::array<int, 3>>, BoundFunction<Enthalpy, std::array<int, 3>>>);
    STATIC_EXPECT(std::same_as<DoubleBound, BoundFunction<Enthalpy, Doubles>>);
    STATIC_EXPECT(!std::same_as<IntegerBound, Bound<Enthalpy, std::array<long, 3>>>);
  };
};

const suite<"function_data_constexpr_bound_calls"> bound_calls_suite = [] {
  tag("fn:fluxion::BoundFunction::operator()") / "the bound and the remaining arguments choose together"_test = [] {
    STATIC_EXPECT(gives<double, DoubleBound, float, Floats>);
    STATIC_EXPECT(gives<float, IntegerBound, float, Floats>);
    STATIC_EXPECT(gives<float, Bound<Enthalpy, Table<3>>, float, Floats>);
    STATIC_EXPECT(gives<double, IntegerBound, int, std::array<int, 3>>);
    STATIC_EXPECT(gives<Lanes, DoubleBound, Lanes, Doubles>);
    STATIC_EXPECT(gives<double, Bound<Enthalpy, Doubles, double>, Floats>);
    STATIC_EXPECT(rejects<DoubleBound, std::complex<float>, std::array<std::complex<float>, 3>>);
    STATIC_EXPECT(rejects<DoubleBound, double>);
    STATIC_EXPECT(rejects<DoubleBound, Doubles, Doubles>);
  };
};

const suite<"function_data_constexpr_bound_into"> bound_into_suite = [] {
  tag("fn:fluxion::BoundFunction::into") / tag("fn:fluxion::detail::CallNumber")
    / "the outputs have the number type of the call"_test = [] {
    STATIC_EXPECT(writes<DoubleBound, float, Floats, double &>);
    STATIC_EXPECT(!writes<DoubleBound, float, Floats, float &>);
    STATIC_EXPECT(writes<IntegerBound, float, Floats, float &>);
    STATIC_EXPECT(!writes<IntegerBound, float, Floats>);
    STATIC_EXPECT(std::is_void_v<fluxion::detail::BoundNumber<Table<3>, int>>);
    STATIC_EXPECT(std::same_as<fluxion::detail::CallNumber<void, int>, double>);
  };
};

// A call evaluates one point; the caller's loop over the points takes the policy
const suite<"function_data_constexpr_policies"> policies_suite = [] {
  tag("fn:fluxion::Function::operator()") / tag("fn:fluxion::Function::into") / tag("fn:fluxion::Function::bind")
    / "a call takes no execution policy"_test = [] {
    STATIC_EXPECT(rejects<Scalar, Parallel, double, double>);
    STATIC_EXPECT(rejects<Norm, Parallel, Doubles>);
    STATIC_EXPECT(!writes<Scalar, const Parallel &, double, double, double &>);
    STATIC_EXPECT(!binds<Enthalpy, const Parallel &, Doubles>);
  };

  tag("fn:fluxion::BoundFunction::operator()") / tag("fn:fluxion::BoundFunction::into")
    / "a bound call takes no execution policy"_test = [] {
    STATIC_EXPECT(rejects<DoubleBound, Parallel, double, Doubles>);
    STATIC_EXPECT(!writes<DoubleBound, const Parallel &, double, Doubles, double &>);
  };
};
}// namespace

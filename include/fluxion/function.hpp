#ifndef FLUXION_FUNCTION_HPP
#define FLUXION_FUNCTION_HPP

/// @file
/// @brief Turns a formula, written as a lambda, into a function that evaluates it.

#include <fluxion/expr.hpp>
#include <fluxion/indexed.hpp>
#include <fluxion/number.hpp>
#include <fluxion/options.hpp>
#include <fluxion/views.hpp>

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <span>
#include <tuple>
#include <type_traits>
#include <utility>

namespace fluxion {

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief A type that `T{ value }` can make from a `Value` without a narrowing conversion.
  template<class T, class Value>
  concept holds = requires(Value value) { T{ value }; };

  /// @brief A type whose size can change, such as `std::valarray`, so it has none for a constant.
  template<class T>
  concept resizable = requires(T &value, std::size_t size) { value.resize(size); };

  /// @brief A type made of floating-point values that names their type, such as `std::complex` or a SIMD type.
  ///
  /// Any other class may hold more digits than a floating-point type, so it has
  /// to divide exact fractions itself, see "Constants" at `evaluation_number`.
  template<class T>
  concept names_value_type = std::floating_point<typename T::value_type> && holds<T, typename T::value_type>;

  /// @brief Finds the floating-point type from which constants of the number type `T` are made.
  ///
  /// This is the widest of `long double`, `double` and `float` that `T` holds. If
  /// it holds none, the type is `float`, and `evaluation_number` rejects `T`.
  ///
  /// @code
  /// static_assert(std::same_as<ConstantSource<std::complex<float>>::type, float>);
  /// @endcode
  template<class T>
  struct ConstantSource
    : std::type_identity<
        std::conditional_t<holds<T, long double>, long double, std::conditional_t<holds<T, double>, double, float>>>
  {
  };

  /// @brief A floating-point type makes its constants itself, also if it is narrower than `float`.
  ///
  /// @code
  /// static_assert(std::same_as<ConstantSource<double>::type, double>);
  /// @endcode
  template<std::floating_point T> struct ConstantSource<T> : std::type_identity<T>
  {
  };

  /// @brief A type made of floating-point values makes its constants from theirs.
  ///
  /// Trying `T{ value }` is not enough for them: in GCC's library,
  /// `std::complex<std::float64_t>` also accepts a `long double`, and rounds it.
  ///
  /// @code
  /// static_assert(std::same_as<ConstantSource<std::complex<double>>::type, double>);
  /// @endcode
  template<names_value_type T> struct ConstantSource<T> : std::type_identity<typename T::value_type>
  {
  };

}// namespace detail

/// @brief A number type that functions compute in, such as `float`, `double`,
/// `long double` and `std::complex<double>`.
///
/// Every `std::floating_point` type is one. These include the extended types of
/// `<stdfloat>`, such as `std::float16_t` and `std::float64_t`, if the compiler has
/// them. Any other type `T` is one if it meets all of these:
/// - It is copyable and not an `Expr`, a `Number` or a container with `resize()`.
/// - It is not an integer: `std::numeric_limits<T>::is_integer` is not `true`.
/// - It has a constructor that makes it from a floating-point value, see
///   "Constants" below. The constructor may be `explicit`. An aggregate does
///   not count: `T{ value }` would set only its first member.
/// - Unary `-` and the binary `+ - * /` accept constant values of it, and their
///   results convert to it implicitly.
///
/// Integers are left out because they drop the fraction of a constant and of
/// a quotient. That includes classes such as big integers, and
/// `std::complex<int>`. An integer of a built-in type may be mixed with an
/// evaluation number, see `Function`.
///
/// **A class without `std::numeric_limits` is trusted** to hold fractions, because
/// nothing else tells. If yours is an integer, specialize
/// `std::numeric_limits` for it, or the constant 0.5 may silently become 0.
///
/// **Constants** of a formula are converted as `T{ value }`, which must not be a
/// narrowing conversion. The value has the first of these types that fits:
/// 1. `T` itself, if it is a floating-point type. So a `std::float128_t` gets all
///    of its digits.
/// 2. `T::value_type`, if that is a floating-point type, as in `std::complex`.
/// 3. The widest of `long double`, `double` and `float`. So a constructor that
///    takes a `double` gets all digits of a `double`.
///
/// **Exact integers and fractions** are rounded to that type in the cases 1 and 2.
/// In case 3, `T` may have more digits than any `value`, as a multiprecision
/// number does, so they are computed in `T`:
/// - 1/3 is `T{ 1 } / T{ 3 }`, with values of the type above.
/// - An integer that `value` cannot hold exactly is put together from parts that
///   it can, such as `T{ high } * T{ 4294967296.0 } + T{ low }` for a `double`.
///   This also applies to an integer argument of a call.
///
/// If the constructor and the operators are `constexpr`, the compiler computes
/// the constants. Otherwise each one is computed once per call, however often
/// the formula uses it. If the division of your type is slow and it has no more
/// digits than a floating-point type, as in a class around a SIMD type, name
/// that type as `value_type`: then no constant needs a division.
///
/// Two limits remain. A number written as a `double`, or computed with one, has only
/// the digits of a `double`: write `Expr{ 1 } / 10` instead of 0.1. And a class with a
/// floating-point `value_type` gets only the digits of that type, so do not name
/// one that is narrower than the class.
///
/// **Other functions and operators** are needed only by formulas that use
/// them. `MathOverrides` describes how a type supplies `exp`, `log` and others.
/// Conditions need the comparison operators.
///
/// SIMD types are evaluation numbers too, such as
/// `std::experimental::native_simd<double>`: one call then computes several states
/// at once. See `<fluxion/simd.hpp>`.
template<class T>
concept evaluation_number =
  std::floating_point<T>
  || (std::copyable<T> && !std::numeric_limits<T>::is_integer
      && !expression_like<T> && !std::is_aggregate_v<T> && !detail::resizable<T>
      && detail::holds<T, typename detail::ConstantSource<T>::type> && requires(const T &lhs, const T &rhs) {
           { -lhs } -> std::convertible_to<T>;
           { lhs + rhs } -> std::convertible_to<T>;
           { lhs - rhs } -> std::convertible_to<T>;
           { lhs * rhs } -> std::convertible_to<T>;
           { lhs / rhs } -> std::convertible_to<T>;
         });

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief The floating-point type through which constants and integers are converted to the number type `T`.
  template<evaluation_number T> using ConstantType = ConstantSource<T>::type;

  /// @brief A floating-point type whose values the floating-point type `T` holds. Of two types with the
  /// same values, only the extended one of `<stdfloat>` holds the other.
  template<class Arg, class T>
  concept widens_to =
    std::floating_point<Arg> && std::floating_point<T> && std::is_same_v<std::common_type_t<Arg, T>, T>;

  /// @brief A floating-point type whose values the class `T` holds and converts from implicitly.
  ///
  /// The value is converted to `ConstantType<T>` first, if `T` converts from that
  /// implicitly, and directly otherwise. The order of the checks matters: merely
  /// asking whether a `std::experimental::simd` converts from an extended type of
  /// `<stdfloat>` is an error inside GCC's library.
  template<class Arg, class T>
  concept converts_exactly =
    std::floating_point<Arg> && !std::floating_point<T> && holds<ConstantType<T>, Arg>
    && (std::convertible_to<ConstantType<T>, T> || (std::convertible_to<Arg, T> && holds<T, Arg>));

  /// @brief A class, such as `std::complex<float>`, that converts to the number type `T` implicitly.
  ///
  /// A conversion to a floating-point type must not lose digits. One to another
  /// class is trusted.
  template<class Arg, class T>
  concept converts_from_class = evaluation_number<Arg> && !std::floating_point<Arg> && std::convertible_to<Arg, T>
                                && (!std::floating_point<T> || holds<T, ConstantType<Arg>>);

  /// @brief A number that converts to `T`: an integer, or a type that `T` holds without losing precision.
  template<class Arg, class T>
  concept converts_to_number = integer_number<Arg> || std::same_as<Arg, T> || widens_to<Arg, T>
                               || converts_exactly<Arg, T> || converts_from_class<Arg, T>;

  /// @brief A number type that all arguments of a call convert to.
  template<class T, class... Args>
  concept holds_arguments = evaluation_number<T> && (converts_to_number<Args, T> && ...);

  /// @brief The only type in a list, which may be repeated; `void` if there is none or more than one.
  ///
  /// @code
  /// static_assert(std::same_as<OnlyType<void, void, float, float>::type, float>);
  /// static_assert(std::same_as<OnlyType<void, float, double>::type, void>);
  /// @endcode
  ///
  /// @tparam Found The type found so far, or `void`. Start with `void`.
  /// @tparam Types The rest of the list, in which `void` does not count.
  template<class Found, class... Types> struct OnlyType : std::type_identity<Found>
  {
  };

  /// @brief The same for a list that is not empty.
  ///
  /// @code
  /// static_assert(std::same_as<OnlyType<float, void>::type, float>);
  /// @endcode
  template<class Found, class First, class... Rest>
  struct OnlyType<Found, First, Rest...>
    : std::conditional_t<std::is_void_v<First> || std::same_as<First, Found>,
        OnlyType<Found, Rest...>,
        std::conditional_t<std::is_void_v<Found>, OnlyType<First, Rest...>, std::type_identity<void>>>
  {
  };

  /// @brief The type that a call computes in: the one of its arguments that all others convert to.
  ///
  /// It is `double` if all arguments are integers, and `void` if there is no such
  /// type or more than one. The order of the arguments does not matter, unlike
  /// for `std::common_type_t`, which combines them from left to right.
  template<class... Args>
  using EvaluationType = std::conditional_t<(integer_number<Args> && ...),
    double,
    typename OnlyType<void, std::conditional_t<holds_arguments<Args, Args...>, Args, void>...>::type>;

  /// @brief Numbers that share a type to compute in.
  template<class... Args>
  concept numeric_arguments = !std::is_void_v<EvaluationType<Args...>>;

  /// @brief Whether a parameter takes an argument when a function is called with symbols.
  ///
  /// @code
  /// static_assert(Accepts<Vec<3>, Table<3>>::value);
  /// static_assert(!Accepts<Vec<3>, Expr>::value);
  /// @endcode
  template<class Parameter, class Arg> struct Accepts : std::false_type
  {
  };

  /// @brief An `Expr` takes an expression or a number.
  ///
  /// @code
  /// static_assert(Accepts<Expr, int>::value);
  /// @endcode
  template<expression_like Arg> struct Accepts<Expr, Arg> : std::true_type
  {
  };

  /// @brief A `Vec` takes a `Vec` of the same size.
  ///
  /// @code
  /// static_assert(Accepts<Vec<3>, Vec<3>>::value);
  /// @endcode
  template<std::size_t Size> struct Accepts<Vec<Size>, Vec<Size>> : std::true_type
  {
  };

  /// @brief A `Vec` takes a `Table` of the same size.
  ///
  /// @code
  /// static_assert(Accepts<Vec<3>, Table<3>>::value);
  /// @endcode
  template<std::size_t Size> struct Accepts<Vec<Size>, Table<Size>> : std::true_type
  {
  };

  /// @brief A `Mat` takes a `Mat` of the same size.
  ///
  /// @code
  /// static_assert(Accepts<Mat<2, 3>, Mat<2, 3>>::value);
  /// @endcode
  template<std::size_t Rows, std::size_t Columns>
  struct Accepts<Mat<Rows, Columns>, Mat<Rows, Columns>> : std::true_type
  {
  };

  /// @brief A `Mat` takes a `Table` of the same size.
  ///
  /// @code
  /// static_assert(Accepts<Mat<2, 3>, Table<2, 3>>::value);
  /// @endcode
  template<std::size_t Rows, std::size_t Columns>
  struct Accepts<Mat<Rows, Columns>, Table<Rows, Columns>> : std::true_type
  {
  };

  /// @brief An expression, a vector or a matrix: what a call inserts a formula for.
  template<class T>
  concept symbol = Accepts<T, T>::value;

  /// @brief A `Vec` of any size.
  template<class T>
  concept vector_symbol = symbol<T> && std::invocable<const T &, int>;

  /// @brief A `Mat` of any size.
  template<class T>
  concept matrix_symbol = symbol<T> && std::invocable<const T &, int, int>;

  /// @brief A `Table` that is gone after the call, as the type of a forwarding reference without `&&`.
  template<class T>
  concept temporary_table = !std::is_lvalue_reference_v<T> && IsTable<std::remove_cv_t<T>>::value;

  /// @brief A type that a parameter of a lambda may have: a symbol or an `Index`, by value or as a `const` reference.
  template<class T>
  concept symbolic_parameter =
    (symbol<std::remove_cvref_t<T>> || std::same_as<std::remove_cvref_t<T>, Index>)
    && (std::same_as<T, std::remove_cvref_t<T>> || std::same_as<T, const std::remove_cvref_t<T> &>);

  /// @brief Contiguous numbers with a size known while compiling, such as `std::array` or `std::span<T, 3>`.
  template<class T>
  concept contiguous_data = requires(const T &data) { std::span{ data }; }
                            && decltype(std::span{ std::declval<const T &>() })::extent != std::dynamic_extent
                            && decltype(std::span{ std::declval<const T &>() })::extent > 0;

  /// @brief What run-time data of the type `Arg` stands for in a call: `void` for anything that is not data.
  ///
  /// `symbol` is the parameter that it can be the argument for, and `number`
  /// the type that it brings into the choice of the number type of the call.
  ///
  /// @code
  /// static_assert(std::is_void_v<Data<Expr>::symbol>);
  /// @endcode
  template<class Arg> struct Data
  {
    using symbol = void;///< not an argument of a call with numbers
    using number = void;///< no number type
  };

  /// @brief A number stands for an `Expr`.
  ///
  /// @code
  /// static_assert(std::same_as<Data<float>::number, float>);
  /// @endcode
  template<class Arg>
    requires integer_number<Arg> || evaluation_number<Arg>
  struct Data<Arg>
  {
    using symbol = Expr;///< the parameter
    using number = Arg;///< the number itself
  };

  /// @brief Contiguous numbers stand for a `Vec`; nothing else converts to one implicitly.
  ///
  /// @code
  /// static_assert(std::same_as<Data<std::array<double, 3>>::symbol, Vec<3>>);
  /// @endcode
  template<contiguous_data Arg> struct Data<Arg>
  {
    using View = decltype(std::span{ std::declval<const Arg &>() });///< what the data converts to
    using symbol = Vec<View::extent>;///< the parameter
    using number = std::remove_cv_t<typename View::element_type>;///< the type of the components
  };

  /// @brief A strided view stands for a `Vec`.
  ///
  /// @code
  /// static_assert(std::same_as<Data<StridedView<const float, 3>>::number, float>);
  /// @endcode
  template<class T, std::size_t Size> struct Data<StridedView<T, Size>>
  {
    using symbol = Vec<Size>;///< the parameter
    using number = std::remove_cv_t<T>;///< the type of the components
  };

  /// @brief A table stands for a `Vec`. Its entries adapt to the other numbers, as an integer does.
  ///
  /// @code
  /// static_assert(std::same_as<Data<Table<3>>::symbol, Vec<3>>);
  /// @endcode
  template<std::size_t Size> struct Data<Table<Size>>
  {
    using symbol = Vec<Size>;///< the parameter
    using number = int;///< adapts, see `Function::operator()`
  };

  /// @brief A table with rows and columns stands for a `Mat`, and adapts as an integer does.
  ///
  /// @code
  /// static_assert(std::same_as<Data<Table<2, 3>>::symbol, Mat<2, 3>>);
  /// @endcode
  template<std::size_t Rows, std::size_t Columns> struct Data<Table<Rows, Columns>>
  {
    using symbol = Mat<Rows, Columns>;///< the parameter
    using number = int;///< adapts, see `Function::operator()`
  };

  /// @brief A view of a matrix, a `MatrixView` or a `std::mdspan` as `MatrixView` describes, stands for a `Mat`.
  ///
  /// @code
  /// static_assert(std::same_as<Data<MatrixView<double, 2, 3>>::symbol, Mat<2, 3>>);
  /// @endcode
  template<matrix_view Arg> struct Data<Arg>
  {
    using symbol = Mat<MatrixData<Arg>::rows, MatrixData<Arg>::columns>;///< the parameter
    using number = std::remove_cv_t<typename MatrixData<Arg>::element>;///< the type of the entries
  };

  /// @brief An array of rows, as a call returns a matrix, stands for a `Mat`.
  ///
  /// @code
  /// static_assert(std::same_as<Data<std::array<std::array<double, 3>, 2>>::symbol, Mat<2, 3>>);
  /// @endcode
  template<class T, std::size_t Rows, std::size_t Columns> struct Data<std::array<std::array<T, Columns>, Rows>>
  {
    using symbol = Mat<Rows, Columns>;///< the parameter
    using number = std::remove_cv_t<T>;///< the type of the entries
  };

  /// @brief The number type that a call with run-time data of the types `Args` computes in, or `void`.
  template<class... Args> using DataNumber = EvaluationType<typename Data<std::remove_cvref_t<Args>>::number...>;

  /// @brief The number type that bound run-time data of the types `Args` brings into the calls of a
  /// `BoundFunction`: the one that they choose, or `void` if they are only integers and tables, which adapt.
  template<class... Args>
  using BoundNumber = std::
    conditional_t<(integer_number<typename Data<std::remove_cvref_t<Args>>::number> && ...), void, DataNumber<Args...>>;

  /// @brief Finds the number type that a call with run-time data of the types `Args` computes in, or `void`.
  ///
  /// A class, so that `CallNumber` can name it with `Bound, Args...`: GCC
  /// rejects them as the arguments of an alias that expands them again.
  ///
  /// @code
  /// static_assert(std::same_as<DataNumberOf<double, float>::type, double>);
  /// @endcode
  ///
  /// @tparam Args The run-time data of the call.
  template<class... Args> struct DataNumberOf : std::type_identity<DataNumber<Args...>>
  {
  };

  /// @brief The number type that a call with run-time data of the types `Args` computes in, or `void`, if
  /// numbers of the type `Bound` were bound before it: the type that they and the data choose together, as if all
  /// were arguments. The data chooses alone if `Bound` is `void`, because nothing was bound or it adapts.
  template<class Bound, class... Args>
  using CallNumber =
    std::conditional_t<std::is_void_v<Bound>, DataNumberOf<Args...>, DataNumberOf<Bound, Args...>>::type;

  /// @brief The types of the arguments of a call.
  ///
  /// @code
  /// static_assert(TypeList<Expr, Vec<3>>::accepts<int, Table<3>>);
  /// @endcode
  template<class... Parameters> struct TypeList
  {
    static constexpr std::size_t size = sizeof...(Parameters);///< number of arguments

    /// Whether symbols and constants of the types `Args` can be the arguments.
    template<class... Args>
    static constexpr bool accepts = [] {
      if constexpr (sizeof...(Args) == sizeof...(Parameters)) {
        return (Accepts<Parameters, Args>::value && ...);
      } else {
        return false;
      }
    }();

    /// Whether run-time data of the types `Args` can be the arguments, see `Data`.
    template<class... Args>
    static constexpr bool takes_data = [] {
      if constexpr (sizeof...(Args) == sizeof...(Parameters)) {
        return (std::same_as<typename Data<std::remove_cvref_t<Args>>::symbol, Parameters> && ...);
      } else {
        return false;
      }
    }();
  };

  /// @brief Some of the types of a `TypeList`, from the position `First` on.
  ///
  /// @code
  /// static_assert(std::same_as<Slice<1, TypeList<Expr, Vec<3>>, std::index_sequence<0>>::type, TypeList<Vec<3>>>);
  /// @endcode
  ///
  /// @tparam First The position of the first type to keep.
  /// @tparam List The `TypeList`.
  /// @tparam Positions `std::index_sequence<0, 1, ..., count - 1>`.
  template<std::size_t First, class List, class Positions> struct Slice;

  /// @brief Keeps the types at `First + Positions`.
  ///
  /// @code
  /// static_assert(std::same_as<Slice<0, TypeList<Expr, Vec<3>>, std::index_sequence<0>>::type, TypeList<Expr>>);
  /// @endcode
  template<std::size_t First, class... Types, std::size_t... Positions>
  struct Slice<First, TypeList<Types...>, std::index_sequence<Positions...>>
    : std::type_identity<TypeList<std::tuple_element_t<First + Positions, std::tuple<Types...>>...>>
  {
  };

  /// @brief Some of the types of a `TypeList`: `Count` of them from the position `First` on.
  template<std::size_t First, std::size_t Count, class List>
  using SliceOf = Slice<First, List, std::make_index_sequence<Count>>::type;

  /// @brief What one result of a lambda, of the type `Part`, gives in a call.
  ///
  /// @code
  /// static_assert(std::same_as<Shape<int>::inserted, Expr>);
  /// @endcode
  template<class Part> struct Shape;

  /// @brief A number or an expression gives an `Expr`, or a number of the number type.
  ///
  /// @code
  /// static_assert(std::same_as<Shape<Expr>::evaluated<float>, float>);
  /// @endcode
  template<expression_like Part> struct Shape<Part>
  {
    using inserted = Expr;///< result of a call with symbols
    /// result of a call that computes in `Number`
    template<class Number> using evaluated = Number;
    /// whether `Out`, as passed to `into`, takes the result
    template<class Number, class Out> static constexpr bool receives = std::same_as<Out, Number &>;
  };

  /// @brief A vector gives a `Vec`, or a `std::array` of numbers.
  ///
  /// @code
  /// static_assert(std::same_as<Shape<Vec<3>>::evaluated<double>, std::array<double, 3>>);
  /// @endcode
  template<std::size_t Size> struct Shape<Vec<Size>>
  {
    using inserted = Vec<Size>;///< result of a call with symbols
    /// result of a call that computes in `Number`
    template<class Number> using evaluated = std::array<Number, Size>;
    /// whether `Out`, as passed to `into`, takes the result
    template<class Number, class Out>
    static constexpr bool receives = std::convertible_to<Out, std::span<Number, Size>>
                                     || std::same_as<std::remove_cvref_t<Out>, StridedView<Number, Size>>;
  };

  /// @brief A view of a matrix of the type `Number` and the size `Rows` x `Columns`, which an output can be.
  template<class Out, class Number, std::size_t Rows, std::size_t Columns>
  concept matrix_output = matrix_view<Out> && std::same_as<typename MatrixData<Out>::element, Number>
                          && MatrixData<Out>::rows == Rows && MatrixData<Out>::columns == Columns;

  /// @brief A matrix gives a `Mat`, or a `std::array` of its rows.
  ///
  /// @code
  /// static_assert(std::same_as<Shape<Mat<2, 3>>::evaluated<double>, std::array<std::array<double, 3>, 2>>);
  /// @endcode
  template<std::size_t Rows, std::size_t Columns> struct Shape<Mat<Rows, Columns>>
  {
    using inserted = Mat<Rows, Columns>;///< result of a call with symbols
    /// result of a call that computes in `Number`
    template<class Number> using evaluated = std::array<std::array<Number, Columns>, Rows>;
    /// whether `Out`, as passed to `into`, takes the result
    template<class Number, class Out>
    static constexpr bool receives =
      std::same_as<Out, evaluated<Number> &> || matrix_output<std::remove_cvref_t<Out>, Number, Rows, Columns>;
  };

  /// @brief One result of a lambda.
  template<class T>
  concept formula = expression_like<T> || symbol<T>;

  /// @brief What the result of a lambda gives in a call; `parts` is empty if it is not a formula.
  ///
  /// @code
  /// static_assert(Results<Table<3>>::parts::size == 0);
  /// @endcode
  template<class Result> struct Results
  {
    using parts = TypeList<>;///< no results
    static constexpr bool matrices = false;///< whether a result is a matrix
  };

  /// @brief A single formula.
  ///
  /// @code
  /// static_assert(std::same_as<Results<Vec<3>>::evaluated<float>, std::array<float, 3>>);
  /// @endcode
  template<formula Result> struct Results<Result>
  {
    using parts = TypeList<Result>;///< one result
    static constexpr bool matrices = matrix_symbol<Result>;///< whether the result is a matrix
    using inserted = Shape<Result>::inserted;///< result of a call with symbols
    /// result of a call that computes in `Number`
    template<class Number> using evaluated = Shape<Result>::template evaluated<Number>;
    /// whether the outputs `Outs`, as passed to `into`, take the result
    template<class Number, class... Outs>
    static constexpr bool receives = [] {
      if constexpr (sizeof...(Outs) == 1) {
        return (Shape<Result>::template receives<Number, Outs> && ...);
      } else {
        return false;
      }
    }();
  };

  /// @brief A `std::tuple` of formulas, which share their work.
  ///
  /// @code
  /// static_assert(std::same_as<Results<std::tuple<Expr, Vec<2>>>::evaluated<double>,
  ///   std::tuple<double, std::array<double, 2>>>);
  /// @endcode
  template<formula... Parts>
    requires(sizeof...(Parts) > 0)
  struct Results<std::tuple<Parts...>>
  {
    using parts = TypeList<Parts...>;///< one result for each element
    static constexpr bool matrices = (matrix_symbol<Parts> || ...);///< whether a result is a matrix
    using inserted = std::tuple<typename Shape<Parts>::inserted...>;///< result of a call with symbols
    /// result of a call that computes in `Number`
    template<class Number> using evaluated = std::tuple<typename Shape<Parts>::template evaluated<Number>...>;
    /// whether the outputs `Outs`, as passed to `into`, take the results, one each and in order
    template<class Number, class... Outs>
    static constexpr bool receives = [] {
      if constexpr (sizeof...(Outs) == sizeof...(Parts)) {
        return (Shape<Parts>::template receives<Number, Outs> && ...);
      } else {
        return false;
      }
    }();
  };

  /// @brief Finds the parameters that are arguments of a call, which are all but the indices.
  ///
  /// @code
  /// static_assert(std::same_as<CallParameters<TypeList<>, const Expr &, Index>::type, TypeList<Expr>>);
  /// @endcode
  ///
  /// @tparam Found The ones found so far. Start with an empty list.
  /// @tparam Parameters The rest of the parameters.
  template<class Found, class... Parameters> struct CallParameters : std::type_identity<Found>
  {
  };

  /// @brief The same for a list that is not empty.
  ///
  /// @code
  /// static_assert(std::same_as<CallParameters<TypeList<Expr>, Vec<3>>::type, TypeList<Expr, Vec<3>>>);
  /// @endcode
  template<class... Found, class First, class... Rest>
  struct CallParameters<TypeList<Found...>, First, Rest...>
    : CallParameters<std::conditional_t<std::same_as<std::remove_cvref_t<First>, Index>,
                       TypeList<Found...>,
                       TypeList<Found..., std::remove_cvref_t<First>>>,
        Rest...>
  {
  };

  /// @brief The parameters and the result of a call operator; only defined if it is `const` or `static`.
  ///
  /// @code
  /// const auto lambda = [](Expr x) { return 2 * x; };
  /// using Lambda = Signature<decltype(&decltype(lambda)::operator())>;
  /// static_assert(Lambda::size == 1);
  /// @endcode
  ///
  /// @tparam Call The type of a pointer to the call operator.
  template<class Call> struct Signature;

  /// @brief The signature of a `static` lambda.
  ///
  /// @code
  /// const auto lambda = [](Expr x) static { return 2 * x; };
  /// @endcode
  template<class Return, class... Parameters, bool Noexcept>
  struct Signature<Return (*)(Parameters...) noexcept(Noexcept)>
  {
    using Arguments = CallParameters<TypeList<>, Parameters...>::type;///< what a call passes
    using Result = std::remove_cvref_t<Return>;///< what the lambda returns
    static constexpr std::size_t size = Arguments::size;///< number of arguments of a call
    static constexpr std::size_t indices = sizeof...(Parameters) - size;///< number of parameters that are indices
    static constexpr bool symbolic = (symbolic_parameter<Parameters> && ...);///< whether all take symbols
    /// Whether a parameter is an index or a vector.
    static constexpr bool components = indices != 0 || (vector_symbol<std::remove_cvref_t<Parameters>> || ...);
    /// Whether a parameter or a result is a matrix.
    static constexpr bool matrices =
      Results<Result>::matrices || (matrix_symbol<std::remove_cvref_t<Parameters>> || ...);
  };

  /// @brief The signature of any other lambda that is not `mutable`.
  ///
  /// @code
  /// const auto lambda = [](Expr x) { return 2 * x; };
  /// @endcode
  template<class Lambda, class Return, class... Parameters, bool Noexcept>
  struct Signature<Return (Lambda::*)(Parameters...) const noexcept(Noexcept)> : Signature<Return (*)(Parameters...)>
  {
  };

  /// @brief A lambda without captures.
  template<class Lambda>
  concept captureless = std::is_empty_v<Lambda> && std::default_initializable<Lambda>;

  /// @brief A lambda with one written-out list of parameters, so not a generic, variadic or `mutable` one.
  template<class Lambda>
  concept fixed_parameters = requires { typename Signature<decltype(&Lambda::operator())>::Result; };

  /// @brief The signature of a lambda with one written-out list of parameters.
  template<class Lambda> using SignatureOf = Signature<decltype(&Lambda::operator())>;

  /// @brief A lambda that takes `Count` arguments. Its indices do not count.
  template<class Lambda, std::size_t Count>
  concept takes_arguments = fixed_parameters<Lambda> && SignatureOf<Lambda>::size == Count;

  /// @brief A lambda whose parameters are all indices, of which it has at least one.
  template<class Lambda>
  concept takes_only_indices = takes_arguments<Lambda, 0> && SignatureOf<Lambda>::indices != 0;

  /// @brief A lambda whose parameters, if it has any, are all symbols or indices.
  template<class Lambda>
  concept takes_symbols = fixed_parameters<Lambda> && SignatureOf<Lambda>::symbolic;

  /// @brief A lambda that returns an expression, a number, a vector, a matrix or a `std::tuple` of them.
  template<class Lambda>
  concept returns_formula = fixed_parameters<Lambda> && Results<typename SignatureOf<Lambda>::Result>::parts::size != 0;

  /// @brief What a lambda gives in a call that computes in `Number`.
  template<class Lambda, class Number>
  using Evaluated = Results<typename SignatureOf<Lambda>::Result>::template evaluated<Number>;

  /// @brief Run-time data that can be the arguments of a lambda from the position `First` on.
  ///
  /// The call computes in the type that they choose together with `Number`, the
  /// type of the bound arguments, or alone if `Number` is `void`; see `CallNumber`.
  template<class Lambda, class Number, std::size_t First, class... Args>
  concept takes_data_at =
    returns_formula<Lambda> && First + sizeof...(Args) <= SignatureOf<Lambda>::size
    && SliceOf<First, sizeof...(Args), typename SignatureOf<Lambda>::Arguments>::template takes_data<Args...>
    && !std::is_void_v<CallNumber<Number, Args...>>;

  /// @brief Run-time data that can be all arguments of a lambda.
  template<class Lambda, class... Args>
  concept evaluates = takes_data_at<Lambda, void, 0, Args...> && sizeof...(Args) == SignatureOf<Lambda>::size;

  /// @brief Whether the arguments `Inputs` and the outputs `Outputs` make a call of `into`.
  ///
  /// @code
  /// const auto lambda = [](Expr x) { return 2 * x; };
  /// static_assert(Writes<decltype(lambda), void, 0, TypeList<double>, TypeList<double &>>::value);
  /// @endcode
  ///
  /// @tparam Lambda The lambda.
  /// @tparam Number The number type of the bound arguments, or `void` if there are none or they adapt.
  /// @tparam First The position of the first argument; the ones before are bound.
  /// @tparam Inputs The arguments, in a `TypeList`.
  /// @tparam Outputs The outputs, as passed, in a `TypeList`.
  template<class Lambda, class Number, std::size_t First, class Inputs, class Outputs> struct Writes;

  /// @brief Checks the arguments first, because the number type of the outputs depends on them.
  ///
  /// @code
  /// const auto lambda = [](Expr x) { return 2 * x; };
  /// static_assert(!Writes<decltype(lambda), void, 0, TypeList<double>, TypeList<float &>>::value);
  /// @endcode
  template<class Lambda, class Number, std::size_t First, class... Inputs, class... Outputs>
  struct Writes<Lambda, Number, First, TypeList<Inputs...>, TypeList<Outputs...>>
  {
    /// Whether the call compiles.
    static constexpr bool value = [] {
      if constexpr (takes_data_at<Lambda, Number, First, Inputs...>
                    && First + sizeof...(Inputs) == SignatureOf<Lambda>::size) {
        return Results<typename SignatureOf<Lambda>::Result>::template receives<CallNumber<Number, Inputs...>,
          Outputs...>;
      } else {
        return false;
      }
    }();
  };

  /// @brief Arguments of a lambda from the position `First` on, followed by one output for each of its results.
  ///
  /// The checks of the sizes are atomic constraints of their own, before `Writes`: so
  /// it is never formed with `First` beyond the arguments, which would make a slice
  /// of about 2^64 types.
  template<class Lambda, class Number, std::size_t First, class... Args>
  concept writes = returns_formula<Lambda> && (First <= SignatureOf<Lambda>::size)
                   && (First + sizeof...(Args) >= SignatureOf<Lambda>::size)
                   && Writes<Lambda,
                     Number,
                     First,
                     SliceOf<0, SignatureOf<Lambda>::size - First, TypeList<Args...>>,
                     SliceOf<SignatureOf<Lambda>::size - First,
                       First + sizeof...(Args) - SignatureOf<Lambda>::size,
                       TypeList<Args...>>>::value;

  /// @brief Arguments that can be inserted into the formula of a lambda, at least one of them a symbol.
  template<class Lambda, class... Args>
  concept inserts =
    fixed_parameters<Lambda> && (symbol<Args> || ...) && SignatureOf<Lambda>::Arguments::template accepts<Args...>;

  /// @brief What a call with symbols returns: an `Expr` if the lambda returns a number, and else what the lambda
  /// returns, with an `Expr` for each number in a `std::tuple`.
  ///
  /// It depends on the arguments only so that a lambda that breaks a rule gives no second message.
  ///
  /// @code
  /// const auto lambda = [](Expr t, Vec<3> x) { return t * x(0); };
  /// static_assert(std::same_as<InsertedFormula<decltype(lambda), Expr, Table<3>>::type, Expr>);
  /// @endcode
  template<class Lambda, class... Args>
    requires inserts<Lambda, Args...>
  struct InsertedFormula : std::type_identity<typename Results<typename SignatureOf<Lambda>::Result>::inserted>
  {
  };

}// namespace detail

/// @brief A function whose first arguments are fixed, with the work that depends only on them done. `Function::bind`
/// makes it.
///
/// It is called like the function, with the remaining arguments, and has `into`
/// too. Its type records the types of the bound arguments, `Fixed`, as `bind`
/// received them. So it is known while compiling what it holds, and `Bound` names
/// the type from them.
///
/// **It holds copies of the values that it needs**, not the views that it was
/// given: numbers in the number type that the bound arguments chose, and bound
/// integers in their own types, exactly. So it is as large as they are. **A bound
/// table is referred to**, not copied, as everywhere: the table must outlive the
/// bound function. Declare it `static constexpr` or at namespace scope. A local
/// `constexpr Table` that is not `static` is gone at the end of its scope, also
/// if a bound function that refers to it is returned from there. A bound function
/// refers to no other data of the caller. It can be copied, and its calls may run
/// at the same time in several threads and under any execution policy, as those of
/// a `Function` may.
///
/// A call computes in the type that the bound arguments and its own arguments
/// choose together, as if all were passed to the function: the values that it
/// holds are converted to that type. So parameters bound as `double` can be used
/// with `float`, which computes in `double`, or with a SIMD type of `double`, which
/// computes in that SIMD type. If only integers and tables are bound, the
/// remaining arguments choose alone, as integers do in any call.
///
/// It cannot be inserted into a formula, because it holds numbers.
///
/// @code
/// const auto enthalpy_at = enthalpy.bind(heat_capacity);  // a BoundFunction
/// const double result = enthalpy_at(300.0, amounts);
/// @endcode
///
/// @tparam F The `Function`.
/// @tparam Fixed The types of the bound arguments, without `const` and references, as `bind` deduces them.
template<class F, class... Fixed> class BoundFunction;

/// @brief A function made from a formula. Create it with `function()`.
///
/// Called with numbers, it evaluates the formula. Called with at least one
/// `Expr`, `Vec` or `Mat`, it inserts the formula into a larger one. A call has one
/// argument for each parameter of the lambda that is not an `Index`; with another
/// number of arguments it does not compile.
///
/// **Run-time data** goes in as views. Results come out by value, or are written
/// into memory of the caller by `into`. For each parameter or result of the lambda:
/// - `Expr`: a number goes in and comes out; `into` writes to a `Number &`.
/// - `Vec<N>`: contiguous numbers of size `N`, a `StridedView` or a `Table<N>` go in.
///   A `std::array<Number, N>` comes out. `into` writes to anything that converts to
///   `std::span<Number, N>`, or to a `StridedView<Number, N>`.
/// - `Mat<R, C>`: a `MatrixView`, a `std::mdspan` as `MatrixView` describes, an array
///   of rows or a `Table<R, C>` goes in. An array of rows,
///   `std::array<std::array<Number, C>, R>`, comes out. `into` writes to a `MatrixView`
///   of any layout, to such a `std::mdspan`, or to an array of rows.
/// - `std::tuple`: a `std::tuple` of the above comes out, and `into` takes one output
///   for each element, in order.
///
/// Contiguous numbers of a size known while compiling, such as `std::array` and
/// `std::span<const double, 3>`, convert to a vector implicitly; other contiguous
/// data, such as a `std::vector`, through `view<N>`. `views.hpp` lists the
/// views. `f.bind(...)` computes in advance what depends only on the first
/// arguments, see `bind`.
///
/// It holds no data and can be copied freely. Calls may run at the same time
/// in several threads.
///
/// **Many points**, such as the cells of a mesh, are evaluated by a loop of the
/// caller, one call for each point. Write it as a standard algorithm with the
/// execution policy of your choice. A function is an ordinary callable, so
/// `std::transform(std::execution::par, t.begin(), t.end(), p.begin(), f)`
/// evaluates `f` at each `t`, and `std::for_each` over `std::views::iota(0uz, cells)`
/// calls `into` for each cell. With a SIMD number type, each call computes a point
/// in each lane, and the loop runs over groups of points.
///
/// A call takes no policy itself. Its sums over components are computed in the
/// call, on one thread, in an order that Fluxion chooses. So a policy decides only
/// which thread computes which point, never the result of a point.
///
/// A call with numbers allocates nothing, takes no lock and throws no exception, so
/// it is safe under every policy, also `par_unseq`, as long as the functions of its
/// number type are; see `MathOverrides`. An exception in an algorithm with a policy
/// ends the program, through `std::terminate`. So where `view<N>` could find a wrong
/// size, check the sizes before the loop.
///
/// libstdc++ runs `par` and `par_unseq` on TBB whenever TBB's headers are
/// installed, and otherwise on the calling thread. So with libstdc++ and TBB's
/// headers installed, a program that runs `par` or `par_unseq` must link TBB, in
/// CMake `TBB::tbb`, or it fails to link.
///
/// @code
/// constexpr auto square = function([](Expr x) { return x * x; });
/// const double result = square(3.0);  // 9.0
/// constexpr auto shifted = function([](Expr x) { return square(x + 1); });  // (x + 1)^2
/// @endcode
///
/// @tparam Lambda The type of the lambda, which has no captures.
/// @tparam Settings The options that its calls with numbers use.
template<class Lambda, Options Settings = Options{}> class Function
{
  static_assert(detail::captureless<Lambda>,
    "fluxion::function: the lambda must not capture anything. Pass values that are known at run time as arguments, and "
    "declare constants and other functions at namespace scope or as static constexpr.");
  static_assert(detail::fixed_parameters<Lambda>,
    "fluxion::function: write out the parameters of the lambda, as in [](Expr x, Expr y). It must not have parameters "
    "of type auto or a variable number of them, and must not be mutable. If it meets these rules, its formula does not "
    "compile, for the reason that the compiler reports separately.");
  // The checks below are only for a lambda that passes the one above, so that each mistake gives one message
  static_assert(!detail::takes_arguments<Lambda, 0> || detail::takes_only_indices<Lambda>,
    "fluxion::function: the lambda has no parameters, so it is a constant. Declare it as one: constexpr Expr name = "
    "...;");
  static_assert(!detail::takes_only_indices<Lambda>,
    "fluxion::function: every parameter of the lambda is an Index, so a call would have no arguments. Write the "
    "formula in the function that uses it, and add the indices to the parameters there.");
  static_assert(!detail::fixed_parameters<Lambda> || detail::takes_symbols<Lambda>,
    "fluxion::function: every parameter of the lambda must be an Expr, a Vec, a Mat or an Index. The number type is "
    "chosen by the call, and a Table is used by its name.");
  static_assert(!detail::fixed_parameters<Lambda> || detail::returns_formula<Lambda>,
    "fluxion::function: the lambda must return an Expr, a Vec, a Mat or a number, which is an integer, a float or a "
    "double, or a std::tuple of them.");
  static_assert(detail::valid_costs(Settings.costs),
    "fluxion::function: every cost in the options must be finite and 0 or greater.");

public:
  /// @brief Stores the lambda without calling it.
  /// @param lambda The lambda that returns the formula.
  explicit constexpr Function(Lambda lambda) : lambda_{ std::move(lambda) } {}

  /// @brief Evaluates the formula for numbers and run-time data.
  ///
  /// The class lists the arguments that each parameter takes. Vectors and
  /// matrices are read where they are, not copied, and are not changed. A table
  /// is read as a vector or a matrix of constants: `attraction(300.0, feed)`.
  ///
  /// **The number type.** All arguments are converted to one type first, and the
  /// whole formula, with its constants, is computed in it: the type of the argument
  /// that all others convert to implicitly and without losing precision. For a
  /// vector or a matrix, the type of its numbers counts, without `const`. The order of
  /// the arguments does not matter. `float` and `double` together compute in `double`.
  /// If no argument has such a type, as for `std::complex<float>` with `double`, or
  /// if two classes convert to each other, the call does not compile.
  ///
  /// The extended floating-point types follow the same rule. Of two types with
  /// the same values, the extended one is used: `std::float64_t` with `double`
  /// computes in `std::float64_t`. `std::float16_t` with `std::bfloat16_t` does not
  /// compile, because neither holds all values of the other; with a `double` as
  /// a third argument, they compute in `double`.
  ///
  /// An integer of any type adapts to the others and does not change the type:
  /// `f(2, 0.5F)` computes in `float`. It is rounded if it has more digits than
  /// that type, and becomes infinite if it is too large for it, as 70000 is for
  /// `std::float16_t`. The entries of a table adapt in the same way. Only integers
  /// and tables compute in `double`.
  ///
  /// A number type that is made from a `double` only explicitly does not mix
  /// with one: write `f(x, T{ 0.5 })`.
  ///
  /// **Results** are returned by value, in memory of the caller: a vector as a
  /// `std::array`, and a matrix as a `std::array` of its rows. A large result
  /// lives on the caller's stack, so for one such as the Hessian of 200
  /// components, use `into`.
  ///
  /// The formula is built and simplified while compiling, so a mistake in it is
  /// a compile error. At run time only its arithmetic is left: nothing is
  /// allocated, and the arguments are not checked. Values outside the domain of
  /// the formula give infinity or NaN, as in `<cmath>`.
  ///
  /// The call does not compile if it needs more scratch memory than the options
  /// allow, or if the number type lacks a function that the formula needs.
  /// `MathOverrides` lists which ones those are; the options do not change them.
  ///
  /// The result can be a constant expression if the formula uses only
  /// `+ - * /`; whether the functions of `<cmath>` can be depends on the compiler.
  /// @param args One argument for each parameter of the lambda that is not an `Index`.
  /// @return The values, in the type that they were computed in.
  template<class... Args>
    requires detail::evaluates<Lambda, Args...>
  [[nodiscard]] constexpr detail::Evaluated<Lambda, detail::DataNumber<Args...>> operator()(
    [[maybe_unused]] const Args &...args) const
  {
    static_cast<void>(lambda_);
    using Formula = detail::SignatureOf<Lambda>;
    if constexpr (Formula::matrices) {
      std::abort();// STUB(#17)
    }
    // A result is a formula or a std::tuple of them, also of one
    if constexpr (!detail::formula<typename Formula::Result>) {
      std::abort();// STUB(#16)
    }
    if constexpr (detail::vector_symbol<typename Formula::Result>) {
      std::abort();// STUB(#15)
    }
    if constexpr (Formula::components) {
      std::abort();// STUB(#14)
    }
    std::abort();// STUB(#6)
  }

  /// @brief Evaluates the formula and writes the results into memory of the caller.
  ///
  /// The arguments come first, as for `operator()`, and then one output for each
  /// result, in the order of the `std::tuple` that the lambda returns. The class
  /// lists the outputs that each result takes. A wrong number of outputs, a wrong
  /// size or another number type than the one the call computes in does not compile.
  ///
  /// The work for all results is shared: ask for everything that you need from one
  /// state in one call. The call allocates nothing, so in a loop over many states it
  /// reuses the outputs. They may be views into larger arrays, such as a column of a
  /// matrix that holds the results of all cells of a mesh.
  ///
  /// **The outputs must not overlap** each other or the arguments. Fluxion does not
  /// check this, and may write a result before it has read all arguments.
  ///
  /// @code
  /// double pressure = 0.0;
  /// std::array<double, 3> potentials{};
  /// state.into(300.0, amounts, pressure, potentials);
  /// @endcode
  ///
  /// @param args One argument for each parameter of the lambda that is not an
  /// `Index`, then one output for each result.
  template<class... Args>
    requires detail::writes<Lambda, void, 0, Args...>
  constexpr void into(Args &&...args) const
  {
    static_cast<void>(std::forward_as_tuple(lambda_, std::forward<Args>(args)...));
    if constexpr (detail::SignatureOf<Lambda>::matrices) {
      std::abort();// STUB(#17)
    }
    std::abort();// STUB(#16)
  }

  /// @brief Computes in advance what depends only on the first arguments, such as parameters read from a file.
  ///
  /// The result is called with the remaining arguments, and gives the same as a
  /// call of this function with all of them, apart from rounding.
  ///
  /// It works for any number of leading arguments, so it also covers fixing the
  /// temperature and varying the composition. Put the arguments that change least
  /// often first in the lambda.
  ///
  /// **The values are copied.** The result holds the numbers that it needs, so the
  /// data that a view refers to may change or be gone afterwards, without effect on
  /// it. **A table is referred to**, as everywhere, so it must outlive the result:
  /// declare it `static constexpr` or at namespace scope, not as a local `constexpr`
  /// of a scope that the result leaves. A temporary table does not compile. The
  /// size of the result is known while compiling; for large data, put it on the
  /// heap yourself.
  ///
  /// The type of the result, a `BoundFunction`, records the types of `args`, and
  /// `Bound` names it.
  ///
  /// **The number type.** The bound arguments choose one among themselves, as for
  /// `operator()`, and the work that depends only on them is done in it. A call of
  /// the result computes in the type that they and its own arguments choose
  /// together, as an unbound call would: `h.bind(parameters)` with `double`
  /// parameters can be called with `float`, which computes in `double`, or with a
  /// `std::experimental::native_simd<double>`, which computes in it. The work done
  /// in advance keeps the precision of the bound type, which is the rounding by
  /// which the results may differ.
  ///
  /// If the bound arguments are only integers and tables, which adapt to any type,
  /// the type stays open: the calls choose it with their own arguments alone, and
  /// compute in it also what depends on the bound integers.
  ///
  /// @code
  /// const std::array<double, 3> heat_capacity = read_heat_capacities();
  /// const auto enthalpy_at = enthalpy.bind(heat_capacity);
  /// const double result = enthalpy_at(300.0, amounts);
  /// @endcode
  ///
  /// @param args The first arguments, at least one, as for `operator()`.
  /// @return The function of the remaining arguments.
  template<class... Args>
    requires(sizeof...(Args) != 0) && detail::takes_data_at<Lambda, void, 0, Args...>
  [[nodiscard]] constexpr BoundFunction<Function, Args...> bind([[maybe_unused]] const Args &...args) const
  {
    static_cast<void>(lambda_);
    std::abort();// STUB(#31)
  }

  /// @brief Rejects a temporary table, which would be gone before the result is used.
  /// @param args The same as for a table that has a name.
  template<class... Args>
    requires(sizeof...(Args) != 0) && detail::takes_data_at<Lambda, void, 0, std::remove_cvref_t<Args>...>
              && (detail::temporary_table<Args> || ...)
  void bind(Args &&...args) const = delete;

  /// @brief Inserts expressions into the formula.
  ///
  /// The formula is built with its own variables, and then the arguments
  /// replace them. So the result is always the formula evaluated at the
  /// arguments, also when it contains a derivative and when an argument is a
  /// number, another formula or repeated: if `f` returns `diff(x * y, x)`,
  /// then `f(z, z)` is `z`.
  ///
  /// Only the formula is inserted, not the options of this function: the ones
  /// of the function that is called with numbers apply to all of its formula.
  ///
  /// For a `Vec`, the argument is a `Vec` or a `Table` of the same size, and for a
  /// `Mat` a `Mat` or a `Table`. So a function of a composition also gives the one for a
  /// fixed composition: `f(t, feed)` with an `Expr` for `t`. A table is referred to
  /// and not copied, and a temporary one does not compile.
  ///
  /// The indices of the formula are its own: they do not clash with indices
  /// in the arguments, as in `f(x(i))`.
  ///
  /// With numbers and tables only, the call evaluates instead. `f(Expr{ 2 })` and
  /// `norm(Vec<3>{ feed })` are constant expressions, with the lifetime and the size
  /// limit that `Expr` describes. If one is too large, make one of the values a
  /// parameter of the lambda.
  /// @param args One argument for each parameter of the lambda that is not an
  /// `Index`, at least one of them an `Expr`, a `Vec` or a `Mat`.
  /// @return The formula: a `Vec` or a `Mat` if the lambda returns one, a `std::tuple`
  /// if it returns one, with an `Expr` for each number in it, and an `Expr` otherwise. It belongs to the function whose
  /// variables are in `args`, or is a constant if there are none.
  /// @throws expression_error if the arguments belong to different functions,
  /// or if inserting them makes a mistake, as listed for `Expr`.
  template<class... Args>
    requires detail::inserts<Lambda, Args...>
  [[nodiscard]] constexpr detail::InsertedFormula<Lambda, Args...>::type operator()(
    [[maybe_unused]] const Args &...args) const
  {
    static_cast<void>(lambda_);
    using Formula = detail::SignatureOf<Lambda>;
    if constexpr (Formula::matrices) {
      std::abort();// STUB(#17)
    }
    // A result is a formula or a std::tuple of them, also of one
    if constexpr (!detail::formula<typename Formula::Result>) {
      std::abort();// STUB(#16)
    }
    if constexpr (detail::vector_symbol<typename Formula::Result>) {
      std::abort();// STUB(#15)
    }
    if constexpr (Formula::components) {
      std::abort();// STUB(#11)
    }
    std::abort();// STUB(#6)
  }

  /// @brief Rejects a temporary table, which would be gone before the formula is used.
  /// @param args The same as for a table that has a name.
  template<class... Args>
    requires detail::inserts<Lambda, std::remove_cvref_t<Args>...> && (detail::temporary_table<Args> || ...)
  void operator()(Args &&...args) const = delete;

private:
  [[no_unique_address]] Lambda lambda_;
};

/// @brief The type of the function of the remaining arguments that `f.bind(args...)` returns, for `args` of the
/// types `Args`.
///
/// It is the `BoundFunction` that records them, so a class can hold one without
/// knowing what it records. Name the types of the arguments that the class binds,
/// such as the view that its constructor receives. A call of `bind` that does not
/// compile has no such type.
///
/// @code
/// class Mixture
/// {
///   fluxion::Bound<decltype(enthalpy), std::span<const double, 3>> enthalpy_;  // with the heat capacities bound
/// public:
///   explicit Mixture(std::span<const double, 3> heat_capacity) : enthalpy_{ enthalpy.bind(heat_capacity) } {}
/// };
/// @endcode
///
/// @tparam F The type of the function, also `const`, as `decltype` gives it for a `constexpr` variable.
/// @tparam Args The types of the bound arguments, without `const` and references.
template<class F, class... Args>
using Bound = decltype(std::declval<const F &>().bind(std::declval<const Args &>()...));

/// @brief The definition of `BoundFunction` for a `Function`.
///
/// @code
/// const auto enthalpy_at = enthalpy.bind(heat_capacity);
/// double result = 0.0;
/// enthalpy_at.into(300.0, amounts, result);
/// @endcode
///
/// It exists only for types that `bind` takes, so other types, or more of them
/// than the function has arguments, name an incomplete type.
///
/// @tparam Lambda The type of the lambda of the function.
/// @tparam Settings The options of the function.
/// @tparam Fixed The types of the bound arguments.
template<class Lambda, Options Settings, class... Fixed>
  requires detail::takes_data_at<Lambda, void, 0, Fixed...>
class BoundFunction<Function<Lambda, Settings>, Fixed...>
{
  // The number type that the bound arguments chose, or void if they are only integers and tables
  using Number = detail::BoundNumber<Fixed...>;

public:
  /// @brief Evaluates the formula with the bound arguments and these.
  ///
  /// The arguments are the same as for `Function::operator()`. The call computes in
  /// the type that they and the bound arguments choose together, as `Function::bind`
  /// describes. Only the work that depends on them is left.
  /// @param args One argument for each remaining parameter of the lambda that is not an `Index`.
  /// @return The values, in the type that they were computed in.
  template<class... Args>
    requires detail::takes_data_at<Lambda, Number, sizeof...(Fixed), Args...>
             && (sizeof...(Fixed) + sizeof...(Args) == detail::SignatureOf<Lambda>::size)
  [[nodiscard]] constexpr detail::Evaluated<Lambda, detail::CallNumber<Number, Args...>> operator()(
    [[maybe_unused]] const Args &...args) const
  {
    static_cast<void>(this);
    std::abort();// STUB(#31)
  }

  /// @brief Evaluates the formula with the bound arguments and these, and writes the results into memory of the
  /// caller.
  ///
  /// The same as `Function::into`, with the remaining arguments.
  /// @param args One argument for each remaining parameter of the lambda that is
  /// not an `Index`, then one output for each result.
  template<class... Args>
    requires detail::writes<Lambda, Number, sizeof...(Fixed), Args...>
  constexpr void into(Args &&...args) const
  {
    static_cast<void>(std::forward_as_tuple(*this, std::forward<Args>(args)...));
    std::abort();// STUB(#31)
  }
};

/// @brief Makes a function from a formula that is written as a lambda.
///
/// The lambda takes its variables as `Expr`, `Vec` or `Mat`. Parameters of the type
/// `Index` are the indices of its sums and not arguments of a call. It returns an
/// `Expr`, a `Vec`, a `Mat` or a number, which makes a constant function:
/// `[](Expr x) { return 2; }` gives 2.0 when called with a `double`, and the exact
/// constant 2 when called with symbols. It runs while compiling, when the
/// function is called, and not here.
///
/// A lambda that breaks one of these rules does not compile, with a message that
/// says which:
/// - It captures nothing. It can use constants and other functions that are
///   declared at namespace scope or as `static constexpr`.
/// - Its parameters are written out, each with its type. A generic lambda, as
///   in `[](auto x)`, and one with a variable number of parameters are rejected,
///   because their parameters are not known before a call.
/// - It has at least one parameter that is not an `Index`, because the number type
///   of a call comes from its arguments. A formula without parameters is a
///   constant, such as `constexpr Expr root = sqrt(Expr{ 2 });`. A sum over nothing
///   but tables belongs into the function that uses it.
/// - It is not `mutable`.
///
/// Default arguments are ignored: a call passes every argument.
///
/// `function<options>(lambda)` changes how the function is computed; `Options`
/// lists what can be changed. The options are part of the type of the function,
/// because they are used while compiling.
///
/// @code
/// constexpr auto volume = function([](Expr radius, Expr height) { return 3.14159 * radius * radius * height; });
/// const double liters = volume(1.0, 2.0);  // 6.28318
/// @endcode
///
/// @tparam Settings The options, a constant.
/// @param lambda The lambda that returns the formula.
/// @return The function, which is called with one argument for each parameter of the lambda that is not an `Index`.
template<Options Settings = Options{}, class Lambda>
[[nodiscard]] constexpr Function<Lambda, Settings> function(Lambda lambda)
{ return Function<Lambda, Settings>{ std::move(lambda) }; }

}// namespace fluxion

#endif

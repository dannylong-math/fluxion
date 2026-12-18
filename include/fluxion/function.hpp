#ifndef FLUXION_FUNCTION_HPP
#define FLUXION_FUNCTION_HPP

/// @file
/// @brief Turns a formula, written as a lambda, into a function that evaluates it.

#include <fluxion/expr.hpp>
#include <fluxion/indexed.hpp>
#include <fluxion/number.hpp>
#include <fluxion/options.hpp>

#include <concepts>
#include <cstddef>
#include <cstdlib>
#include <limits>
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
    /// Whether numbers go in and one number comes out.
    static constexpr bool scalar =
      ((std::same_as<std::remove_cvref_t<Parameters>, Expr> || std::same_as<std::remove_cvref_t<Parameters>, Index>)
        && ...)
      && expression_like<Result>;
    /// Whether a parameter is an index or a vector.
    static constexpr bool components = indices != 0 || (vector_symbol<std::remove_cvref_t<Parameters>> || ...);
    /// Whether a parameter or the result is a matrix.
    static constexpr bool matrices = matrix_symbol<Result> || (matrix_symbol<std::remove_cvref_t<Parameters>> || ...);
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

  /// @brief A lambda that returns an expression, a number, a vector or a matrix.
  template<class Lambda>
  concept returns_formula =
    fixed_parameters<Lambda>
    && (expression_like<typename SignatureOf<Lambda>::Result> || symbol<typename SignatureOf<Lambda>::Result>);

  /// @brief A lambda that computes one number from `Count` numbers.
  template<class Lambda, std::size_t Count>
  concept scalar_formula = takes_arguments<Lambda, Count> && SignatureOf<Lambda>::scalar;

  /// @brief Arguments that can be inserted into the formula of a lambda, at least one of them a symbol.
  template<class Lambda, class... Args>
  concept inserts =
    fixed_parameters<Lambda> && (symbol<Args> || ...) && SignatureOf<Lambda>::Arguments::template accepts<Args...>;

  /// @brief What a call with symbols returns: an `Expr` if the lambda returns a number, and else what the lambda
  /// returns.
  ///
  /// It depends on the arguments only so that a lambda that breaks a rule gives no second message.
  ///
  /// @code
  /// const auto lambda = [](Expr t, Vec<3> x) { return t * x(0); };
  /// static_assert(std::same_as<InsertedFormula<decltype(lambda), Expr, Table<3>>::type, Expr>);
  /// @endcode
  template<class Lambda, class... Args>
    requires inserts<Lambda, Args...>
  struct InsertedFormula
    : std::
        conditional<expression_like<typename SignatureOf<Lambda>::Result>, Expr, typename SignatureOf<Lambda>::Result>
  {
  };

}// namespace detail

/// @brief A function made from a formula. Create it with `function()`.
///
/// Called with numbers, it evaluates the formula. Called with at least one
/// `Expr`, `Vec` or `Mat`, it inserts the formula into a larger one. A call has one
/// argument for each parameter of the lambda that is not an `Index`; with another
/// number of arguments it does not compile.
///
/// **Not available yet** is evaluating a function that takes or returns a `Vec` or
/// a `Mat`. Such a function can only be inserted so far. This includes calls with
/// a `Table` but without a symbol: if `attraction` takes an `Expr` and a `Vec`,
/// `attraction(300.0, feed)` does not compile yet, and neither does `norm(feed)`. A
/// table holds numbers, so these calls will evaluate the formula. The entries adapt
/// to the type of the other arguments, as an integer does, and a call with only
/// tables and integers will compute in `double`. Until then, insert the table into
/// a function of the other arguments, and select one component of a vector:
///
/// @code
/// constexpr auto feed_attraction = function([](Expr t) { return attraction(t, feed); });
/// const double result = feed_attraction(300.0);
/// constexpr auto first_rate = function([](Expr t) { return rates(t)(0); });
/// @endcode
///
/// It holds no data and can be copied freely. Calls may run at the same time
/// in several threads.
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
    "double.");
  static_assert(detail::valid_costs(Settings.costs),
    "fluxion::function: every cost in the options must be finite and 0 or greater.");

public:
  /// @brief Stores the lambda without calling it.
  /// @param lambda The lambda that returns the formula.
  explicit constexpr Function(Lambda lambda) : lambda_{ std::move(lambda) } {}

  /// @brief Evaluates the formula for numbers.
  ///
  /// So far, this is only for a lambda that takes and returns numbers, besides its
  /// indices. The description of the class says what to do with a `Vec` or a `Mat`.
  ///
  /// All arguments are converted to one type first, and the whole formula,
  /// with its constants, is computed in it: the type of the argument that all
  /// others convert to implicitly and without losing precision. The order of the
  /// arguments does not matter. `float` and `double` together compute in `double`.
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
  /// `std::float16_t`. Only integers compute in `double`.
  ///
  /// A number type that is made from a `double` only explicitly does not mix
  /// with one: write `f(x, T{ 0.5 })`.
  ///
  /// The formula is built and simplified while compiling, so a mistake in it is
  /// a compile error. At run time only its arithmetic is left: nothing is
  /// allocated, and the arguments are not checked. Outside the domain that the
  /// formula states with `assume`, the result is unspecified, see `domain.hpp`;
  /// `in_domain` checks the arguments.
  ///
  /// The call does not compile if it needs more scratch memory than the options
  /// allow, or if the number type lacks a function that the formula needs.
  /// `MathOverrides` lists which ones those are; the options do not change them.
  ///
  /// The result can be a constant expression if the formula uses only
  /// `+ - * /`; whether the functions of `<cmath>` can be depends on the compiler.
  /// @param args One number for each parameter of the lambda that is not an `Index`.
  /// @return The value, in the type it was computed in.
  template<class... Args>
    requires detail::numeric_arguments<Args...> && detail::scalar_formula<Lambda, sizeof...(Args)>
  [[nodiscard]] constexpr detail::EvaluationType<Args...> operator()([[maybe_unused]] Args... args) const
  {
    static_cast<void>(lambda_);
    if constexpr (detail::SignatureOf<Lambda>::components) {
      std::abort();// STUB(#14)
    }
    std::abort();// STUB(#6)
  }

  /// @brief Checks whether numbers are in the domain that the formula states with `assume`.
  ///
  /// A call does not check its arguments, and gives an unspecified result outside
  /// the domain, see `domain.hpp`. This checks them instead, for tests, debug builds
  /// and data from outside the program. It checks every fact of the formula where
  /// it applies, see `assume`: also those of the functions inserted into it, one in
  /// a value of `select` only where that value is chosen, and one with an `Index`
  /// for every value of it. A formula without facts accepts every argument.
  ///
  /// It takes the same arguments as a call with numbers, and computes in the same
  /// type, see the call operator. That type must have comparisons that give a `bool`,
  /// so check SIMD numbers one lane at a time, with their `value_type`. An equality holds
  /// within the tolerance that `assume` defines: the square root of the machine
  /// epsilon of that type, times the sum of the absolute values of the terms of both
  /// sides. So `sum(x) == 1` accepts fractions whose sum is off by rounding, but not
  /// by 1e-6 in `double`, and no equality with an infinite or NaN term holds. For a
  /// class without `std::numeric_limits`, the epsilon is that of the floating-point
  /// type that its constants are made from.
  ///
  /// It computes the two sides of each fact, so it takes about as long as a call.
  /// It throws only if the operations of the number type do. A NaN argument fails
  /// every fact that depends on it, also one with `!=`.
  ///
  /// @code
  /// constexpr auto root = function([](Expr x) {
  ///   assume(x >= 0);
  ///   return sqrt(x);
  /// });
  /// const bool valid = root.in_domain(-1.0);  // false
  /// @endcode
  ///
  /// @param args One number for each parameter of the lambda that is not an `Index`.
  /// @return Whether every fact holds for them.
  template<class... Args>
    requires detail::numeric_arguments<Args...> && std::invocable<const Function &, Args...>
             && std::totally_ordered<detail::EvaluationType<Args...>>
  [[nodiscard]] constexpr bool in_domain([[maybe_unused]] Args... args) const
  {
    static_cast<void>(lambda_);
    std::abort();// STUB(#22)
  }

  /// @brief Inserts expressions into the formula.
  ///
  /// The formula is built with its own variables, and then the arguments
  /// replace them. So the result is always the formula evaluated at the
  /// arguments, also when it contains a derivative and when an argument is a
  /// number, another formula or repeated: if `f` returns `diff(x * y, x)`,
  /// then `f(z, z)` is `z`.
  ///
  /// Only the formula is inserted, as written, together with its facts, which
  /// become facts about the arguments, see `assume`. Its equalities are never
  /// applied to the formula that is inserted: the function that is called with
  /// numbers applies them, after its own derivatives. So if `g` assumes
  /// `simplex(x)`, `gradient(g(t, y), y)` is the gradient of the formula of `g` as
  /// written, not of one in which `sum(y)` was already replaced by 1. The options
  /// of this function are not inserted: the ones of the function that is called
  /// with numbers apply to all of its formula.
  ///
  /// For a `Vec`, the argument is a `Vec` or a `Table` of the same size, and for a
  /// `Mat` a `Mat` or a `Table`. So a function of a composition also gives the one for a
  /// fixed composition: `f(t, feed)` with an `Expr` for `t`. A table is referred to
  /// and not copied, and a temporary one does not compile.
  ///
  /// The indices of the formula are its own: they do not clash with indices
  /// in the arguments, as in `f(x(i))`.
  ///
  /// With numbers only, the call evaluates instead. With numbers and tables only,
  /// it will do so too, but does not compile yet, see the class. `f(Expr{ 2 })` and
  /// `norm(Vec<3>{ feed })` are constant expressions, with the lifetime and the size
  /// limit that `Expr` describes. If one is too large, make one of the values a
  /// parameter of the lambda.
  /// @param args One argument for each parameter of the lambda that is not an
  /// `Index`, at least one of them an `Expr`, a `Vec` or a `Mat`.
  /// @return The formula: a `Vec` or a `Mat` if the lambda returns one, and an
  /// `Expr` otherwise. It belongs to the function whose variables are in `args`,
  /// or is a constant if there are none.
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

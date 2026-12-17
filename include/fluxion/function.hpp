#ifndef FLUXION_FUNCTION_HPP
#define FLUXION_FUNCTION_HPP

/// @file
/// @brief Turns a formula, written as a lambda, into a function that evaluates it.

#include <fluxion/expr.hpp>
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

  /// @brief A type that a parameter of a lambda may have.
  template<class T>
  concept symbolic_parameter = std::same_as<T, Expr> || std::same_as<T, const Expr &>;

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
    static constexpr std::size_t size = sizeof...(Parameters);///< number of parameters
    static constexpr bool symbolic = (symbolic_parameter<Parameters> && ...);///< whether all take symbols
    using Result = std::remove_cvref_t<Return>;///< what the lambda returns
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

  /// @brief A lambda that takes `Count` arguments.
  template<class Lambda, std::size_t Count>
  concept takes_arguments = fixed_parameters<Lambda> && Signature<decltype(&Lambda::operator())>::size == Count;

  /// @brief A lambda whose parameters, if it has any, are all symbols.
  template<class Lambda>
  concept takes_symbols = fixed_parameters<Lambda> && Signature<decltype(&Lambda::operator())>::symbolic;

  /// @brief A lambda that returns an expression or a number.
  template<class Lambda>
  concept returns_formula =
    fixed_parameters<Lambda> && expression_like<typename Signature<decltype(&Lambda::operator())>::Result>;

}// namespace detail

/// @brief A function made from a formula. Create it with `function()`.
///
/// Called with numbers, it evaluates the formula. Called with at least one
/// `Expr`, it inserts the formula into a larger one. A call with another
/// number of arguments than the lambda has parameters does not compile.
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
    "of type auto or a variable number of them, and must not be mutable.");
  // The checks below are only for a lambda that passes the one above, so that each mistake gives one message
  static_assert(!detail::takes_arguments<Lambda, 0>,
    "fluxion::function: the lambda has no parameters, so it is a constant. Declare it as one: constexpr Expr name = "
    "...;");
  static_assert(!detail::fixed_parameters<Lambda> || detail::takes_symbols<Lambda>,
    "fluxion::function: every parameter of the lambda must be an Expr. The number type is chosen by the call.");
  static_assert(!detail::fixed_parameters<Lambda> || detail::returns_formula<Lambda>,
    "fluxion::function: the lambda must return an Expr or a number, which is an integer, a float or a double.");
  static_assert(detail::valid_costs(Settings.costs),
    "fluxion::function: every cost in the options must be finite and 0 or greater.");

public:
  /// @brief Stores the lambda without calling it.
  /// @param lambda The lambda that returns the formula.
  explicit constexpr Function(Lambda lambda) : lambda_{ std::move(lambda) } {}

  /// @brief Evaluates the formula for numbers.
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
  /// allocated, and the arguments are not checked. Values outside the domain of
  /// the formula give infinity or NaN, as in `<cmath>`.
  ///
  /// The call does not compile if it needs more scratch memory than the options
  /// allow, or if the number type lacks a function that the formula needs.
  /// `MathOverrides` lists which ones those are; the options do not change them.
  ///
  /// The result can be a constant expression if the formula uses only
  /// `+ - * /`; whether the functions of `<cmath>` can be depends on the compiler.
  /// @param args One number for each parameter of the lambda.
  /// @return The value, in the type it was computed in.
  template<class... Args>
    requires detail::numeric_arguments<Args...> && detail::takes_arguments<Lambda, sizeof...(Args)>
  [[nodiscard]] constexpr detail::EvaluationType<Args...> operator()([[maybe_unused]] Args... args) const
  {
    static_cast<void>(lambda_);
    std::abort();// STUB(#6)
  }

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
  /// With numbers only, the call evaluates instead. `f(Expr{ 2 })` is a constant
  /// expression, with the lifetime and the size limit that `Expr` describes. If
  /// it is too large, make one of the values a parameter of the lambda.
  /// @param args One expression or number for each parameter of the lambda, at least one an `Expr`.
  /// @return The expression, which belongs to the function whose variables are
  /// in `args`, or a constant if there are none.
  /// @throws expression_error if the arguments belong to different functions,
  /// or if inserting them makes a mistake, as listed for `Expr`.
  template<class... Args>
    requires detail::symbolic_arguments<Args...> && detail::takes_arguments<Lambda, sizeof...(Args)>
  [[nodiscard]] constexpr Expr operator()([[maybe_unused]] Args... args) const
  {
    static_cast<void>(lambda_);
    std::abort();// STUB(#6)
  }

private:
  [[no_unique_address]] Lambda lambda_;
};

/// @brief Makes a function from a formula that is written as a lambda.
///
/// The lambda takes its variables as `Expr` and returns an `Expr` or a number,
/// which makes a constant function: `[](Expr x) { return 2; }` gives 2.0 when
/// called with a `double`, and the exact constant 2 when called with symbols.
/// It runs while compiling, when the function is called, and not here.
///
/// A lambda that breaks one of these rules does not compile, with a message that
/// says which:
/// - It captures nothing. It can use constants and other functions that are
///   declared at namespace scope or as `static constexpr`.
/// - Its parameters are written out, each with its type. A generic lambda, as
///   in `[](auto x)`, and one with a variable number of parameters are rejected,
///   because their parameters are not known before a call.
/// - It has at least one parameter, because the number type of a call comes
///   from its arguments. A formula without parameters is a constant, such as
///   `constexpr Expr root = sqrt(Expr{ 2 });`.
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
/// @return The function, which is called with one argument for each parameter of the lambda.
template<Options Settings = Options{}, class Lambda>
[[nodiscard]] constexpr Function<Lambda, Settings> function(Lambda lambda)
{ return Function<Lambda, Settings>{ std::move(lambda) }; }

}// namespace fluxion

#endif

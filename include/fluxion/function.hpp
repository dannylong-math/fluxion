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

  /// @brief A type made of floating-point values, such as `std::complex` or a SIMD type, names theirs.
  ///
  /// Trying `T{ value }` is not enough for them: in GCC's library,
  /// `std::complex<std::float64_t>` also accepts a `long double`, and rounds it.
  ///
  /// @code
  /// static_assert(std::same_as<ConstantSource<std::complex<double>>::type, double>);
  /// @endcode
  template<class T>
    requires std::floating_point<typename T::value_type> && holds<T, typename T::value_type>
  struct ConstantSource<T> : std::type_identity<typename T::value_type>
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

  /// @brief The first type that is not an integer, or `double` if there is none.
  ///
  /// @code
  /// static_assert(std::same_as<FirstNonInteger<int, float, long>::type, float>);
  /// @endcode
  template<class... Args> struct FirstNonInteger : std::type_identity<double>
  {
  };

  /// @brief The same for at least one type.
  ///
  /// @code
  /// static_assert(std::same_as<FirstNonInteger<int, long>::type, double>);
  /// @endcode
  template<class First, class... Rest>
  struct FirstNonInteger<First, Rest...>
    : std::conditional_t<std::integral<First>, FirstNonInteger<Rest...>, std::type_identity<First>>
  {
  };

  /// @brief The common type of the arguments of a call that are not integers, or `double` if all are.
  ///
  /// The integers are left out, because `std::common_type_t` has no answer for
  /// some of them: a SIMD type of `double` has one with `int`, but not with `long`.
  template<class... Args>
  using EvaluationType =
    std::common_type_t<std::conditional_t<std::integral<Args>, typename FirstNonInteger<Args...>::type, Args>...>;

  /// @brief The floating-point type through which constants and integers are converted to the number type `T`.
  template<evaluation_number T> using ConstantType = ConstantSource<T>::type;

  /// @brief A floating-point type whose values `T` holds without losing precision.
  template<class Arg, class T>
  concept converts_exactly = holds<T, Arg> && holds<ConstantType<T>, Arg>;

  /// @brief A number that converts to `T`: an integer, or a type that `T` holds without losing precision.
  template<class Arg, class T>
  concept converts_to_number = integer_number<Arg>
                               || (evaluation_number<Arg> && std::convertible_to<Arg, T>
                                   && (!std::floating_point<Arg> || converts_exactly<Arg, T>));

  /// @brief Numbers that share a type to compute in.
  template<class... Args>
  concept numeric_arguments = requires {
    typename EvaluationType<Args...>;
  } && evaluation_number<EvaluationType<Args...>> && (converts_to_number<Args, EvaluationType<Args...>> && ...);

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
  /// with its constants, is computed in it: their common type, as in C++
  /// arithmetic. `float` and `double` together compute in `double`. A mix that
  /// would lose precision, such as `std::complex<float>` with `double`, does not
  /// compile.
  ///
  /// The extended floating-point types follow the same rule. Of two types with
  /// the same values, the extended one is used: `std::float64_t` with `double`
  /// computes in `std::float64_t`. `std::float16_t` with `std::bfloat16_t` does not
  /// compile, because neither holds all values of the other.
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
  /// allow, or if the number type lacks a function that the formula needs (see
  /// `MathOverrides`).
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

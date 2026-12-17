#ifndef FLUXION_FUNCTION_HPP
#define FLUXION_FUNCTION_HPP

/// @file
/// @brief Turns a formula, written as a lambda, into a function that evaluates it.

#include <fluxion/expr.hpp>
#include <fluxion/number.hpp>

#include <concepts>
#include <cstddef>
#include <cstdlib>
#include <type_traits>
#include <utility>

namespace fluxion {

/// @brief A number type that functions compute in, such as `float`, `double`,
/// `long double` and `std::complex<double>`.
///
/// Besides the floating-point types, it is any type `T` that meets all of these:
/// - It is copyable and not an `Expr`.
/// - A `float` converts to it implicitly, and `T{ value }` with a `float` is not
///   a narrowing conversion. So it can hold fractions.
/// - Unary `-` and the binary `+ - * /` accept constant values of it, and their
///   results convert to it implicitly.
///
/// Integers are not such a type, because dividing them drops the fraction, and
/// neither are types made from them, such as `std::complex<int>`. An integer may
/// be mixed with an evaluation number, see `Function`.
template<class T>
concept evaluation_number = std::floating_point<T>
                            || (!std::integral<T> && !std::same_as<T, Expr> && std::copyable<T>
                                && std::convertible_to<float, T> && requires(float value) { T{ value }; }// not narrowing
                                && requires(const T &lhs, const T &rhs) {
                                     { -lhs } -> std::convertible_to<T>;
                                     { lhs + rhs } -> std::convertible_to<T>;
                                     { lhs - rhs } -> std::convertible_to<T>;
                                     { lhs * rhs } -> std::convertible_to<T>;
                                     { lhs / rhs } -> std::convertible_to<T>;
                                   });

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief The common type of the arguments of a call, or `double` if all are integers.
  template<class... Args>
  using EvaluationType =
    std::conditional_t<std::integral<std::common_type_t<Args...>>, double, std::common_type_t<Args...>>;

  /// @brief A number that converts to `T`: an integer, or a type that `T` holds without losing precision.
  template<class Arg, class T>
  concept converts_to_number =
    integer_number<Arg>
    || (evaluation_number<Arg> && std::convertible_to<Arg, T>
        && (!std::floating_point<Arg> || requires(Arg value) { T{ value }; }));// braces reject narrowing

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
template<class Lambda> class Function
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

public:
  /// @brief Stores the lambda without calling it.
  /// @param lambda The lambda that returns the formula.
  explicit constexpr Function(Lambda lambda) : lambda_{ std::move(lambda) } {}

  /// @brief Evaluates the formula for numbers.
  ///
  /// All arguments are converted to one type first, and the whole formula,
  /// with its constants, is computed in it: their common type, as in C++
  /// arithmetic. An integer adapts to the others, so `f(2, 0.5F)` computes in
  /// `float`; `float` and `double` together compute in `double`; only integers
  /// compute in `double`. A mix that would lose precision, such as
  /// `std::complex<float>` with `double`, does not compile.
  ///
  /// The formula is built and simplified while compiling, so a mistake in it is
  /// a compile error. At run time only its arithmetic is left: nothing is
  /// allocated, and the arguments are not checked. Values outside the domain of
  /// the formula give infinity or NaN, as in `<cmath>`.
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
/// @code
/// constexpr auto volume = function([](Expr radius, Expr height) { return 3.14159 * radius * radius * height; });
/// const double liters = volume(1.0, 2.0);  // 6.28318
/// @endcode
///
/// @param lambda The lambda that returns the formula.
/// @return The function, which is called with one argument for each parameter of the lambda.
template<class Lambda> [[nodiscard]] constexpr Function<Lambda> function(Lambda lambda)
{ return Function<Lambda>{ std::move(lambda) }; }

}// namespace fluxion

#endif

#ifndef FLUXION_FUNCTION_HPP
#define FLUXION_FUNCTION_HPP

/// @file
/// @brief Turns a formula, written as a lambda, into a function that evaluates it.

#include <fluxion/expr.hpp>
#include <fluxion/number.hpp>

#include <concepts>
#include <cstdlib>
#include <type_traits>
#include <utility>

namespace fluxion {

/// @brief A number type that functions compute in, such as `float`, `double`,
/// `long double` and `std::complex<double>`.
///
/// Besides the floating-point types, it is any copyable type with `+ - * /`
/// that a `float` converts to implicitly. Integers are not such a type, but
/// may be mixed with one, see `Function`.
template<class T>
concept evaluation_number = std::floating_point<T>
                            || (!std::integral<T> && !std::same_as<T, Expr> && std::copyable<T>
                                && std::convertible_to<float, T> && requires(const T &lhs, const T &rhs) {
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

  /// @brief The symbol that a lambda receives for an argument of type `Arg`.
  ///
  /// It depends on `Arg` although the result never differs: Clang 22 checks an
  /// alias that ignores its parameter only once, for any number of arguments.
  template<class Arg> using Symbol = std::conditional_t<std::is_void_v<Arg>, void, Expr>;

  /// @brief A lambda that takes one symbol for each of `Args` and returns an expression or a number.
  template<class Lambda, class... Args>
  concept formula_of = std::invocable<const Lambda &, Symbol<Args>...>
                       && expression_like<std::remove_cvref_t<std::invoke_result_t<const Lambda &, Symbol<Args>...>>>;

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
  static_assert(std::is_empty_v<Lambda> && std::default_initializable<Lambda>,
    "fluxion::function: the lambda must not capture anything. Pass values that are known at run time as arguments, and "
    "declare constants and other functions at namespace scope or as static constexpr.");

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
    requires detail::numeric_arguments<Args...> && detail::formula_of<Lambda, Args...>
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
  /// With numbers only, the call evaluates instead. Write `f(Expr{ 2 })` to get
  /// an exact expression.
  /// @param args One expression or number for each parameter of the lambda, at least one an `Expr`.
  /// @return The expression, which belongs to the function whose variables are in `args`.
  /// @throws expression_error if the arguments belong to different functions,
  /// or if inserting them makes a mistake, as listed for `Expr`.
  template<class... Args>
    requires detail::symbolic_arguments<Args...> && detail::formula_of<Lambda, Args...>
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
/// It must not capture anything, which is a compile error; it can use
/// constants and other functions that are declared at namespace scope or as
/// `static constexpr`. It runs while compiling, when the function is called,
/// and not here.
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

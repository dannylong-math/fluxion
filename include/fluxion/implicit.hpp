#ifndef FLUXION_IMPLICIT_HPP
#define FLUXION_IMPLICIT_HPP

/// @file
/// @brief Variables defined by an equation: the solution y of residual(y, parameters...) = 0.
///
/// `implicit` stands for the solution in a formula, like any other expression.
/// A call with numbers finds it with Newton's method, and derivatives come from
/// the implicit function theorem, so they are exact to rounding:
///
/// @code
/// constexpr auto balance = function([](Expr y, Expr x) { return y * y * y + y - x; });
/// constexpr auto root = function([](Expr x) { return implicit(balance, 1, x); });
/// constexpr auto slope = function([](Expr x) { return diff(root(x), x); });  // 1 / (3 y^2 + 1)
/// const double y = root(10.0);  // 2.0
/// @endcode

#include <fluxion/expr.hpp>
#include <fluxion/function.hpp>
#include <fluxion/indexed.hpp>
#include <fluxion/options.hpp>

#include <cstddef>
#include <cstdlib>
#include <type_traits>

namespace fluxion {

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief The default of `SolverOptions::iterations`.
  inline constexpr std::size_t default_iterations = 50;

}// namespace detail

/// @brief The settings of Newton's method for one `implicit`, given as `implicit<settings>(...)`.
///
/// Name the members that you want to change; the others keep their defaults.
/// The settings are part of the formula, like its numbers: a function that
/// inserts another one solves with the settings of the inserted one, and the
/// `Options` of a function do not change them.
///
/// **Stopping.** Newton's method starts at the guess and stops after the first
/// step after which every component y_k of the unknown satisfies
/// |step_k| <= tolerance * |y_k|. The result is the value after that step. Newton's
/// error after a step is about the square of the step, so the default tolerance
/// gives nearly all digits of the number type, unless the derivative of the
/// residual is close to 0 at the solution.
///
/// The test is relative, so near a solution of 0 it holds only if a step is
/// exactly 0, and such a solution often gives NaN. If the solution can be 0 or
/// very close to it, solve for a shifted unknown, such as 1 + y.
///
/// @code
/// inline constexpr SolverOptions patient{ .iterations = 200 };  // for a poor guess
/// constexpr auto root = function([](Expr x) { return implicit<patient>(balance, 1, x); });
/// @endcode
struct SolverOptions
{
  /// The most Newton steps, at least 1. If the test above does not hold after
  /// this many, every component of the solution is NaN.
  std::size_t iterations = detail::default_iterations;

  /// The largest step, relative to the solution, after which Newton's method
  /// stops: at least 0 and less than 1. The default 0 stands for the square root
  /// of the machine epsilon of the number type that the call computes in, such
  /// as 1.5e-8 for `double` and 3.5e-4 for `float`. For a class, such as a SIMD
  /// type, it is the epsilon of the floating-point type from which its constants
  /// are made, see `evaluation_number`.
  ///
  /// A value that you set is used for every number type. One below the rounding
  /// error of the residual, such as 1e-12 for a call in `float`, is never reached,
  /// so that every call gives NaN.
  double tolerance = 0;
};

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief The first type of a list, or `void` if it is empty.
  ///
  /// @code
  /// static_assert(std::same_as<FirstType<TypeList<Vec<3>, Expr>>::type, Vec<3>>);
  /// @endcode
  template<class List> struct FirstType : std::type_identity<void>
  {
  };

  /// @brief The first type of a list that is not empty.
  ///
  /// @code
  /// static_assert(std::same_as<FirstType<TypeList<Expr>>::type, Expr>);
  /// @endcode
  template<class First, class... Rest> struct FirstType<TypeList<First, Rest...>> : std::type_identity<First>
  {
  };

  /// @brief The type of the unknown of a residual: that of the first argument of its lambda.
  template<class Lambda> using UnknownOf = FirstType<typename SignatureOf<Lambda>::Arguments>::type;

  /// @brief What an unknown can be: an `Expr`, or a `Vec` for a system of equations.
  template<class T>
  concept unknown = std::same_as<T, Expr> || vector_symbol<T>;

  /// @brief A lambda whose first argument is an unknown, and which returns one equation for each of its components.
  ///
  /// A residual of an `Expr` returns an `Expr` or a number. One of a `Vec` returns
  /// a `Vec` of the same size.
  template<class Lambda>
  concept residual_lambda =
    fixed_parameters<Lambda> && SignatureOf<Lambda>::size != 0 && unknown<UnknownOf<Lambda>>
    && (std::same_as<typename SignatureOf<Lambda>::Result, UnknownOf<Lambda>>
        || (std::same_as<UnknownOf<Lambda>, Expr> && expression_like<typename SignatureOf<Lambda>::Result>));

  /// @brief A guess and parameters that fit the arguments of a residual, in this order.
  ///
  /// The guess takes the place of the unknown, so it is a number or an `Expr` for
  /// an `Expr`, and a `Vec` or a `Table` of the same size for a `Vec`.
  template<class Lambda, class... Args>
  concept solvable = residual_lambda<Lambda> && SignatureOf<Lambda>::Arguments::template accepts<Args...>;

}// namespace detail

/// @brief The solution of an equation, or of a small system of equations, for use in a formula.
///
/// The result y satisfies `residual(y, parameters...) == 0`. Its value is found
/// with Newton's method when a function that contains it is called with numbers.
/// For an `Expr`, the unknown is one number; for a `Vec<N>`, it is N numbers that
/// solve N equations together.
///
/// **The residual** is a `Function`, made with `function()`. Its first argument
/// is the unknown, and the others are the parameters of the equation, which are
/// passed to `implicit` after the guess, in the same order. Lambdas cannot
/// capture, so that is how the equation gets values from the lambda that solves
/// it: `implicit(balance, guess, t, c)` solves `balance(y, t, c) == 0` for `y`.
/// The residual is an ordinary function, so it can be called on its own, for
/// example to check a solution, and it can be used for several equations. Its
/// `Options` are not used, as with any function that is inserted.
///
/// **The guess** is where Newton's method starts: a formula of the parameters, a
/// number, or for a `Vec` a `Table`. It is computed at run time with the other
/// formulas. A guess close to the solution needs fewer steps, and can decide which
/// solution is found if there are several. No derivative depends on it.
///
/// **The settings**, `SolverOptions`, are a template argument, so they are chosen
/// where the equation is written, and not by the caller of the function.
///
/// **If Newton's method does not converge**, every component of the result is NaN,
/// and so is every value and derivative computed from it. This also happens if the
/// residual or its derivative is NaN or infinite at a step, or if the matrix of
/// derivatives is singular. There is no other report and nothing throws at run
/// time: test the results of the call with `std::isnan`. A comparison with NaN is
/// false, so a `select` that depends on the solution chooses its second value and
/// does not pass the NaN on; test the solution itself there. With a SIMD type,
/// each lane stops on its own, so its result does not depend on the other lanes,
/// and a lane that does not converge is NaN without changing the others.
///
/// **Derivatives** by the parameters follow from the implicit function theorem:
/// `diff(y, x)` is `-(dF/dy)^-1 dF/dx` at the solution, and second derivatives are
/// the derivatives of that. They are as exact as the solution itself. A derivative
/// by a parameter on which the residual does not depend is 0.
///
/// **Simplification** sees only the equation, not its solution: Fluxion solves no
/// equation symbolically, even one that it could, as `y - x == 0`. To state what is
/// known about the solution, such as its sign, `assume` it in the lambda that calls
/// `implicit`, as for any other expression.
///
/// **Cost.** Each step evaluates the residual and its matrix of derivatives, and
/// solves a dense linear system: about N^3 / 3 multiplications for N unknowns.
/// The parts of the residual that do not depend on the unknown, such as
/// `exp(energy / t)`, are computed once, before the first step. The unknown and
/// the matrix live in the scratch memory of the call, see `Options`. This is meant
/// for small systems, up to a few dozen unknowns; large and sparse systems are not
/// supported.
///
/// **What a number type needs**, besides what the residual and its derivatives
/// need, see `MathOverrides`: the comparison `<=`, and if it does not give a `bool`,
/// `select` and `all_of(condition)`, which `<fluxion/simd.hpp>` has for
/// `std::experimental::simd`. So `std::complex` cannot be used.
///
/// @code
/// constexpr auto balance = function([](Expr y, Expr x) { return y * y * y + y - x; });
/// constexpr auto root = function([](Expr x) { return implicit(balance, x / 2, x); });
/// const double y = root(10.0);  // 2.0, the solution of y^3 + y = 10
/// @endcode
///
/// @tparam Settings The settings of Newton's method, a constant.
/// @param residual The function that is 0 at the solution. Its first argument is the unknown.
/// @param guess The start of Newton's method, which takes the place of the unknown.
/// @param parameters The other arguments of `residual`, in its order. Each one is
/// an expression, a number, a `Vec`, a `Mat` or a `Table`.
/// @return The solution: an `Expr` or a `Vec`, as the unknown of the residual. It
/// belongs to the function whose variables are in `guess` and `parameters`, or is a
/// constant if there are none. A constant stays a formula, which is solved when
/// the call that uses it runs.
/// @throws expression_error if the residual does not depend on the unknown, if an
/// argument has an index that no sum or `vec` has used up, as in `implicit(r, x(i), x(i))`,
/// if the arguments belong to different functions, or for another mistake, as listed
/// for `Expr`.
template<SolverOptions Settings = SolverOptions{},
  class Lambda,
  Options ResidualSettings,
  class Guess,
  class... Parameters>
  requires detail::solvable<Lambda, Guess, Parameters...>
[[nodiscard]] constexpr detail::UnknownOf<Lambda> implicit(
  [[maybe_unused]] const Function<Lambda, ResidualSettings> &residual,
  [[maybe_unused]] const Guess &guess,
  [[maybe_unused]] const Parameters &...parameters)
{
  static_assert(Settings.iterations > 0 && Settings.tolerance >= 0 && Settings.tolerance < 1,
    "fluxion::implicit: the settings need at least 1 iteration and a tolerance of at least 0 and less than 1.");
  if constexpr (detail::vector_symbol<detail::UnknownOf<Lambda>>) {
    std::abort();// STUB(#34)
  }
  std::abort();// STUB(#33)
}

/// @brief Rejects a temporary table, which would be gone before the formula is used.
///
/// @code
/// constexpr Table<3> unbonded{ 1, 1, 1 };  // give the table a name instead
/// @endcode
///
/// @tparam Settings The settings of Newton's method.
/// @param residual The function that is 0 at the solution.
/// @param args The guess and the parameters.
template<SolverOptions Settings = SolverOptions{}, class Lambda, Options ResidualSettings, class... Args>
  requires detail::solvable<Lambda, std::remove_cvref_t<Args>...> && (detail::temporary_table<Args> || ...)
void implicit(const Function<Lambda, ResidualSettings> &residual, Args &&...args) = delete;

}// namespace fluxion

#endif

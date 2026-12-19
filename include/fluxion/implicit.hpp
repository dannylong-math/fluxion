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
#include <limits>
#include <type_traits>

namespace fluxion {

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief The default of `SolverOptions::iterations`.
  inline constexpr std::size_t default_iterations = 50;

}// namespace detail

/// @brief The settings of Newton's method for one `implicit`, given as `implicit<settings>(...)`.
///
/// Write it with designated initializers, as below, naming the members that you
/// want to change; the others keep their defaults. `tolerance` and `scale` are
/// both `double`, so `SolverOptions{ 50, 1e-8, 1.0 }` would compile with the two
/// swapped as well. The settings are part of the formula, like its numbers: a
/// function that inserts another one solves with the settings of the inserted
/// one, and the `Options` of a function do not change them.
///
/// **Stopping.** Newton's method starts at the guess g and takes the steps s_1,
/// s_2 and so on. It stops after the first step k after which every component
/// y_k of the unknown passes one of these tests, with the components of the guess
/// and of the steps that belong to it:
///
///     (1)  |s_k| <= tolerance * max(|y_k|, scale)
///     (2)  k >= 2,  q_k <= 1/4  and  q_k^2 * |s_k| <= tolerance^2 * |g_k|,
///          where q_k = |s_k| / |s_(k-1)|
///
/// The result is the value after that step. Test (1) is the usual one: near a
/// solution, Newton's error after a step is about the square of the step divided
/// by the size of the solution, so the default tolerance gives nearly all digits
/// of the number type, relative to the larger of the solution and `scale`.
///
/// Test (2) is for a solution at or near 0, also one that changes sign as a
/// parameter varies. There the rounding errors of the residual keep the steps from
/// becoming small relative to the solution, so that (1) does not hold. A step of
/// at most a quarter of the one before shows that Newton's method is in its fast
/// phase, where the error after a step is about q_k^2 * |s_k|, and (2) asks that
/// error to be below tolerance^2 * |g_k|. Steps that shrink slowly, as they do far
/// from the solution, never pass (2).
///
/// So the result is within about tolerance^2 * max(|y_k|, |g_k|, scale) of the
/// solution, if `scale` is not much larger than the solution (see `scale`): with
/// the default tolerance, nearly all digits of the largest of the three. A guess
/// that is 10^n times larger than the solution can cost n of its digits; one of
/// its size costs none. If the derivative of the residual is close to 0 at the
/// solution, Newton's method converges slowly, and the result has about half of
/// the digits, or is NaN if the solution is 0 as well. A guess that is 0 where the
/// solution is too never passes (2), such as `x / 2` for a solution that is 0 at
/// x = 0: set `scale` for it. The tests look at the steps, not at the residual, so
/// they rely on the residual being smooth near the solution.
///
/// **In the number type of the call.** The tests run in the number type `T` that
/// the call computes in. `tolerance` and `scale` are converted to it as the
/// constants of a formula are, through the floating-point type from which the
/// constants of `T` are made: `T` itself if it is one, see `evaluation_number`. A
/// `scale` above the largest finite value of that type, such as 1e5 for
/// `std::float16_t` or 1e39 for `float`, cannot be held, and every call in `T`
/// gives NaN. A tolerance that is too small for that type only makes the tests
/// stricter, see `tolerance`.
///
/// @code
/// inline constexpr SolverOptions patient{ .iterations = 200 };  // for a poor guess
/// constexpr auto root = function([](Expr x) { return implicit<patient>(balance, 1, x); });
/// @endcode
struct SolverOptions
{
  /// The most Newton steps, at least 1. If no step passes the tests above
  /// within this many, every component of the solution is NaN.
  std::size_t iterations = detail::default_iterations;

  /// The size of a step, relative to the solution or to `scale`, at which Newton's
  /// method stops, see test (1) above; the error of the result is then about its
  /// square, relative to the largest of the solution, the guess and `scale`. 0 for
  /// the default, or a value above 0 and below 1.
  ///
  /// The default is the square root of the machine epsilon of the number type `T`
  /// that the call computes in: of `std::numeric_limits<T>::epsilon()` where that is
  /// specialized, as for the floating-point types and most multiprecision classes,
  /// such as 1.5e-8 for `double` and 3.5e-4 for `float`. For a class without it,
  /// such as a SIMD type, it is the epsilon of the floating-point type from which
  /// its constants are made, see `evaluation_number`. A class without it that has
  /// more digits than that type then gets only as many as that type: specialize
  /// `std::numeric_limits` for it, or set a smaller tolerance.
  ///
  /// A value above 0 is used for every number type. One below the rounding error
  /// of the residual, such as 1e-12 for a call in `float`, is reached only by a
  /// step of exactly 0, so that nearly every call gives NaN.
  double tolerance = 0;

  /// The smallest size that test (1) above measures a step against, in the units
  /// of the unknown: at least 0 and finite. The default 0 leaves test (1) relative
  /// to the solution. Set it if both the guess and the solution can be 0 or very
  /// close to it, to about the size of the solution where it is not. In test (1)
  /// it works as an absolute tolerance of tolerance * scale: a smaller step ends
  /// Newton's method wherever it is. So a scale of about the size of the solution
  /// gives a result within about tolerance^2 * scale of it, and a much larger one
  /// can end Newton's method early, within only about tolerance * scale. The same
  /// value applies to every component of a `Vec`.
  double scale = 0;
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
/// **If Newton's method does not converge**, that is if no step passes the tests of
/// `SolverOptions` in time, every component of the result is NaN, and so is every
/// value and derivative computed from it. This also happens if the residual or its
/// derivative is NaN or infinite at a step, if the matrix of derivatives is
/// singular, or if the number type cannot hold `scale`. There is no other report
/// and nothing throws at run time: test the results of the call with `std::isnan`.
/// A comparison with NaN is false, so a `select` that depends on the solution
/// chooses its second value and does not pass the NaN on; test the solution itself
/// there. With a SIMD type, each lane stops on its own, so its result does not
/// depend on the other lanes, and a lane that does not converge is NaN without
/// changing the others.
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
/// need, see `MathOverrides`: the comparisons `<` and `<=`. If they do not give a
/// `bool`, it also needs `select` (see `MathOverrides`) and a function
/// `all_of(condition)`, which tells whether a condition holds in every lane. It is
/// found by argument-dependent lookup, as `std::experimental::all_of` is for a
/// condition of `std::experimental::simd`, so write it in the namespace of the
/// condition's type; `MathOverrides` cannot supply it. For `std::experimental::simd`,
/// include `<fluxion/simd.hpp>` for `select`. So `std::complex` cannot be used.
///
/// **An index in an argument** works as it does in a call of a `Function`, as in
/// `f(x(i))`: the result has that index too, and stands for one independent
/// solution for each of its values, which a sum or a `vec` then uses up. So
/// `vec<N>(i, implicit(r, 1, x(i)))` solves N equations of one unknown each, one by
/// one, and is the way to write N equations that do not depend on each other. Each
/// costs a few operations per step, and each stops and fails on its own, as a lane
/// of a SIMD type does. The same N equations as one `Vec` residual would be solved
/// together, at N^3 / 3 multiplications per step, and would all be NaN if one fails.
/// The indices of the residual are its own, and do not clash with those of the
/// arguments.
///
/// **Printing.** `to_string` writes the solution as `implicit(residual, guess,
/// parameters...)`, without the settings. The residual is written as the formula
/// of its own arguments, as `to_string` writes a function. They are named `y0`,
/// `y1` and so on, in the order of its lambda's parameters that are not an
/// `Index`, so that they are not mistaken for the variables `x0`, `x1` of the
/// function that uses it. Its indices are named `i`, `j` and so on, as in any
/// function: they belong to the residual alone, and are not those of the formula
/// around it. The residual of a `Vec` is written as the formula of its component
/// with the index `i`, as a function that returns a `Vec` is, and a component of
/// the solution as `implicit(...)(i)` or `implicit(...)(0)`, with the subscript
/// that the formula around it gives that component. For the example below the
/// text is like `implicit(y0^3 + y0 - y1, x0/2, x0)`; how each
/// formula in it is written is up to `to_string`.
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
/// @throws expression_error if the residual does not depend on the unknown, that is
/// if its derivative by the unknown simplifies to 0: for a `Vec`, if no component of
/// the residual depends on any component of the unknown. A `Vec` residual of which
/// only some components do not depend on the unknown, or that does not depend on
/// some component of it, has a singular matrix of derivatives, which gives NaN at run
/// time, see above. Also throws if the arguments belong to different functions, or
/// for another mistake, as listed for `Expr` and `Index`, such as an index that is
/// left in the result of the lambda.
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
  static_assert(Settings.iterations > 0 && Settings.tolerance >= 0 && Settings.tolerance < 1 && Settings.scale >= 0
                  && Settings.scale <= std::numeric_limits<double>::max(),
    "fluxion::implicit: the settings need at least 1 iteration, a tolerance of 0 for the default or one above 0 and "
    "below 1, and a scale that is at least 0 and finite.");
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

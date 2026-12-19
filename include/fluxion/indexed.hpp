#ifndef FLUXION_INDEXED_HPP
#define FLUXION_INDEXED_HPP

/// @file
/// @brief Formulas over components: indices, vectors, matrices, tables of constants, sums and products.
///
/// They are written as on paper. The mixing rule that sums x_i x_j a_ij over
/// i and j is `sum(i, j, x(i) * x(j) * a(i, j))`, where `i` and `j` are parameters
/// of the lambda. `Index` has the rules.
///
/// **Execution policies.** `sum` and `dot` of tables, which add up numbers at
/// run time, also take a policy of `<execution>` as their first argument, as the
/// standard algorithms do. A sum in a formula takes none: it is computed in each
/// call of the function, see `Function`.

#include <fluxion/expr.hpp>
#include <fluxion/number.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdlib>
#include <execution>
#include <initializer_list>
#include <limits>
#include <numeric>
#include <span>
#include <string>
#include <type_traits>
#include <utility>

namespace fluxion {

/// @brief An index of a formula, such as the i in the sum of x_i.
///
/// Indices are parameters of the lambda, besides its arguments. They are not
/// part of the call: a function made from `[](Expr t, Vec<3> x, Index i)` takes
/// two arguments. They may stand anywhere in the list of parameters.
///
/// Subscripts are written in parentheses, as in `x(i)` and `a(i, j)`, and count
/// from 0. Square brackets do not compile.
///
/// **Range.** A sum, product or `vec` gives its index all values from 0 on for which
/// every subscript in its term is in range. In `sum(i, x(i))` with a `Vec<3>`, `i` runs
/// over 0, 1 and 2. `x(i + 1)` is the component after `x(i)`, so in
/// `sum(i, x(i + 1) - x(i))` it runs over 0 and 1. An index can be used in any number
/// of sums, and has a range of its own in each.
///
/// An index is never negative, also if all its subscripts are shifted. For the same `x`,
/// `sum(i, x(i + 1))` is `x(1) + x(2)`, without `x(0)`. In `sum(i, x(i - 1))`, `i` runs
/// over 1, 2 and 3, which adds up all components.
///
/// **Sizes.** All vectors that a term subscripts with the same index have to have
/// the same size, so that a sum cannot silently stop at the shortest one. A
/// shorter vector is allowed only where shifts make up for the difference: the
/// last value of the index has to select the last component of every shorter vector
/// and of at least one of the longest. This allows the sum over a staggered grid,
/// `sum(i, h(i) * (x(i + 1) - x(i)))` with a `Vec<3>` for `x` and a `Vec<2>` for `h`,
/// but not `sum(i, h(i) * x(i))`, which would ignore `x(2)`. The rows and the columns
/// of a table or matrix count like the components of a vector.
///
/// Every subscript counts that was written to build the term, also one that
/// cancels. Of a vector made with `vec`, only its own size and subscript count, not
/// the subscripts in the formula of its components.
///
/// An index is not a number: to use its value, put the values into a `Table`.
///
/// **Mistakes** throw `expression_error`, which is a compile error when the
/// expression is part of a `function`:
/// - vectors of different sizes in one term, unless shifts make up for it, see "Sizes"
/// - an index that is left in the result of the lambda, as in `return x(i);`
/// - a sum, product or `vec` over a shifted index, as in `sum(i + 1, ...)`
/// - a sum or product of a term without a subscript with its index, as in
///   `sum(i, t)`: write `3 * t`
/// - a fixed subscript that is out of range, as in `x(3)` for a `Vec<3>`
/// - combining indices and variables that belong to different functions
///
/// An index is valid only while the lambda that received it runs. Only
/// `function()` makes one.
///
/// @code
/// constexpr auto roughness = function([](Vec<5> x, Index i) { return sum(i, pow(x(i + 1) - x(i), 2)); });
/// @endcode
class Index
{
public:
  /// @brief An index exists only as a parameter of a lambda.
  Index() = delete;

  /// @brief Shifts an index up.
  /// @param index The index, which may be shifted already.
  /// @param shift By how much; may be negative.
  /// @return The shifted index, for use as a subscript.
  template<integer_number T>
  [[nodiscard]] friend constexpr Index operator+([[maybe_unused]] Index index, [[maybe_unused]] T shift)
  {
    std::abort();// STUB(#11)
  }

  /// @brief Shifts an index down.
  /// @param index The index, which may be shifted already.
  /// @param shift By how much; may be negative.
  /// @return The shifted index, for use as a subscript.
  template<integer_number T>
  [[nodiscard]] friend constexpr Index operator-([[maybe_unused]] Index index, [[maybe_unused]] T shift)
  {
    std::abort();// STUB(#11)
  }
};

/// @brief An index whose terms are written out one by one. `unroll` makes it.
///
/// @code
/// const Unrolled each = unroll(i);
/// const Expr total = sum(each, coefficients(i) * x(i));
/// @endcode
class Unrolled
{
public:
  /// @brief Use `unroll` to make one.
  Unrolled() = delete;
};

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief An execution policy of the standard library, such as `std::execution::par`, also `const` or a reference.
  template<class Policy>
  concept execution_policy = std::is_execution_policy_v<std::remove_cvref_t<Policy>>;

  /// @brief What can select a component: an `Index` or an integer.
  template<class T>
  concept subscript = std::same_as<T, Index> || integer_number<T>;

  /// @brief Subscripts of which at least one is an `Index`, so that they select an expression.
  template<class... Subscripts>
  concept symbolic_subscripts = (subscript<Subscripts> && ...) && (std::same_as<Subscripts, Index> || ...);

  /// @brief The sizes of a table: one or two, all at least 1.
  template<std::size_t... Extents>
  concept table_extents = (sizeof...(Extents) == 1 || sizeof...(Extents) == 2) && ((Extents > 0) && ...);

  /// @brief A type that an entry of a table can be made from.
  template<class T>
  concept table_entry = integer_number<T> || double_number<T>;

  /// @brief Whether a type is a `Table`.
  ///
  /// @code
  /// static_assert(IsTable<Table<3>>::value);
  /// @endcode
  template<class T> struct IsTable : std::false_type
  {
  };

  /// @brief A callable that takes one position for each of the sizes and returns an entry.
  ///
  /// A table can be called like that too, but making a table from one of another size is a mistake.
  template<class Generator, std::size_t... Extents>
  concept table_generator = !IsTable<Generator>::value && std::invocable<const Generator &, decltype(Extents)...>
                            && table_entry<std::invoke_result_t<const Generator &, decltype(Extents)...>>;

}// namespace detail

/// @brief Constants with one or two subscripts, such as the parameters of each component.
///
/// `Table<3>` has 3 entries and `Table<2, 3>` has 2 rows and 3 columns. A `Table`
/// holds its entries as `double`, row by row and without gaps.
///
/// **With an `Index`**, as in `table(i)`, a subscript gives an expression for use
/// in a lambda. **With integers only**, as in `table(0)`, it gives the `double`
/// itself. In the same way, `sum` and `dot` of nothing but tables give a
/// `double`. Such a number is not tied to a lambda, and has no limit on its size.
///
/// **Declare a table at namespace scope or as `static constexpr`**, also in a
/// class. Formulas refer to it by its address and never copy it, so it exists
/// once in the program, in read-only memory. If you pass a table to a function of
/// your own, pass it by reference, because a copy is a local variable.
///
/// A formula is valid only as long as the tables that it refers to:
/// - A temporary table, as in `dot(x, Table<3>{ 1, 2, 3 })`, does not compile in a
///   formula.
/// - A `function` or a `constexpr` formula does not compile if it still refers to
///   a table that is a plain local variable.
/// - A constant formula that is made at run time, as in `const Vec<3> v{ local };`,
///   does compile. Fluxion cannot check it, so do not use it after the table is gone.
///
/// Fluxion reads the entries while compiling, for example to see that a table is
/// symmetric. Tables with the same size and the same entries count as the same.
///
/// **An entry outside the domain of a function** is common: a feed has a 0 for each
/// component that is absent. What it does depends on the subscripts:
/// - With an `Index` that is not written out, as in `table(i)` or `table(i, 0)`, an
///   entry counts as a value at run time, and so never throws. If an entry is 0,
///   `sum(i, 1 / table(i))` is infinite, `log(table(i))` is minus infinity there, and
///   `sum(i, table(i) * log(table(i)))` is NaN.
/// - If every `Index` among the subscripts is written out, see `unroll`, an entry is
///   a number in the formula like any other. Then all three throw
///   `expression_error`, as listed for `Expr`, even in a term with the coefficient 0.
///
/// `xlogx(table(i))` is 0 for such an entry in both cases. A `Vec` or `Mat` whose
/// place a table takes follows the same rules. With integers only, as in `x(0)`, its
/// component is a number in the formula too.
///
/// `table(0)` itself is a `double`, so C++ and not Fluxion computes `1 / table(0)`. To
/// use it with a function, make it an expression: `log(Expr{ table(0) })`.
///
/// A call computes with the entries converted to its number type, so a
/// `long double` gets only the digits of a `double`. Data that is known only at
/// run time is an argument of the function instead: a `Vec` or a `Mat`.
///
/// @code
/// constexpr Table<3> covolume{ 1.0, 2.0, 4.0 };
/// constexpr Table<2, 3> coefficients{ { 1, 0, 2 }, { 0, 1, 0 } };
/// static_assert(covolume(1) == 2.0);
/// static_assert(coefficients(0, 2) == 2.0);
/// constexpr auto mixture = function([](Vec<3> x, Index i) { return sum(i, x(i) * covolume(i)); });
/// @endcode
///
/// @tparam Extents The number of entries, or the numbers of rows and columns.
template<std::size_t... Extents>
  requires detail::table_extents<Extents...>
class Table
{
public:
  /// @brief Creates a table with one subscript from its entries.
  /// @param entries One number for each entry.
  /// @throws expression_error if there are more or fewer entries than the table
  /// has, or if one is infinite or not a number.
  constexpr Table(std::initializer_list<double> entries)
    requires(sizeof...(Extents) == 1)
  {
    require_count("entries", entries.size(), size());
    std::ranges::transform(entries, entries_.begin(), finite);
  }

  /// @brief Creates a table with two subscripts from its rows, as in `{ { 1, 2 }, { 3, 4 } }`.
  /// @param rows The entries of each row, in braces.
  /// @throws expression_error if a number of rows or of entries in a row does
  /// not match, or if an entry is infinite or not a number.
  constexpr Table(std::initializer_list<std::initializer_list<double>> rows)
    requires(sizeof...(Extents) == 2)
  {
    require_count("rows", rows.size(), extents.front());
    auto next = entries_.begin();
    for (const std::initializer_list<double> &row : rows) {
      require_count("entries in a row", row.size(), extents.back());
      next = std::ranges::transform(row, next, finite).out;
    }
  }

  /// @brief Creates a table by computing each entry.
  ///
  /// @code
  /// constexpr Table<3, 3> distance{ [](std::size_t row, std::size_t column) {
  ///   return row > column ? row - column : column - row;
  /// } };
  /// @endcode
  ///
  /// @param generator Called with the position of each entry, as one or two
  /// `std::size_t`. Returns the entry: an integer, a `float` or a `double`.
  /// @throws expression_error if an entry is infinite or not a number.
  template<class Generator>
    requires detail::table_generator<Generator, Extents...>
  explicit constexpr Table(const Generator &generator)
  {
    if constexpr (sizeof...(Extents) == 1) {
      for (std::size_t entry = 0; entry < size(); ++entry) {
        entries_.at(entry) = finite(static_cast<double>(generator(entry)));
      }
    } else {
      // Two loops, because GCC limits the steps of each loop at compile time
      for (std::size_t row = 0; row < extents.front(); ++row) {
        for (std::size_t column = 0; column < extents.back(); ++column) {
          entries_.at((row * extents.back()) + column) = finite(static_cast<double>(generator(row, column)));
        }
      }
    }
  }

  /// @brief Reads an entry.
  /// @param subscripts The position, counted from 0: one integer, or the row and the column.
  /// @return The entry.
  /// @throws expression_error if the position is out of range.
  template<integer_number... Subscripts>
    requires(sizeof...(Subscripts) == sizeof...(Extents))
  [[nodiscard]] constexpr double operator()(Subscripts... subscripts) const
  {
    std::size_t position = 0;
    ((position = (position * Extents) + in_range(subscripts, Extents)), ...);
    return entries_.at(position);
  }

  /// @brief Uses the table in a formula, as in `table(i)`, `table(i, j)` or `table(i, 0)`.
  /// @param subscripts One subscript, or the row and the column; at least one is an `Index`.
  /// @return The entry, as an expression that belongs to the lambda of the index.
  /// @throws expression_error for a mistake, as listed for `Index`.
  template<class... Subscripts>
    requires detail::symbolic_subscripts<Subscripts...> && (sizeof...(Subscripts) == sizeof...(Extents))
  [[nodiscard]] constexpr Expr operator()([[maybe_unused]] Subscripts... subscripts) const &
  {
    static_cast<void>(this);
    std::abort();// STUB(#11)
  }

  /// @brief Rejects a temporary table, which would be gone before the formula is used.
  /// @param subscripts The same as for a table that has a name.
  template<class... Subscripts>
    requires detail::symbolic_subscripts<Subscripts...> && (sizeof...(Subscripts) == sizeof...(Extents))
  void operator()(Subscripts... subscripts) const && = delete;

  /// @brief The number of entries.
  /// @return The product of the sizes.
  [[nodiscard]] static constexpr std::size_t size() noexcept { return (Extents * ...); }

  /// @brief The entries in memory, row by row.
  /// @return A pointer to `size()` values, valid as long as the table.
  [[nodiscard]] constexpr const double *data() const noexcept { return entries_.data(); }

private:
  static constexpr std::array extents{ Extents... };

  /// @brief Throws unless a number of parts is the expected one.
  /// @param parts What was counted.
  /// @param given How many there are.
  /// @param expected How many there should be.
  static constexpr void require_count(const char *parts, std::size_t given, std::size_t expected)
  {
    if (given != expected) {
      throw expression_error{ "wrong number of " + std::string{ parts } + " in a table: " + std::to_string(given)
                              + " instead of " + std::to_string(expected) };
    }
  }

  /// @brief Throws if an entry is infinite or not a number.
  /// @param entry The entry.
  /// @return The same entry.
  [[nodiscard]] static constexpr double finite(double entry)
  {
    constexpr double largest = std::numeric_limits<double>::max();
    // A NaN fails both comparisons
    if (entry >= -largest && entry <= largest) { return entry; }
    throw expression_error{ "an entry of a table is infinite or not a number" };
  }

  /// @brief Throws if a subscript is out of range.
  /// @param position The subscript.
  /// @param extent The number of positions.
  /// @return The subscript as an unsigned number.
  [[nodiscard]] static constexpr std::size_t in_range(integer_number auto position, std::size_t extent)
  {
    if (std::cmp_less(position, 0) || std::cmp_greater_equal(position, extent)) {
      throw expression_error{ "subscript " + std::to_string(position) + " is out of range for a size of "
                              + std::to_string(extent) };
    }
    return static_cast<std::size_t>(position);
  }

  std::array<double, size()> entries_{};
};

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief Every `Table` is one.
  ///
  /// @code
  /// static_assert(IsTable<Table<2, 3>>::value);
  /// @endcode
  template<std::size_t... Extents> struct IsTable<Table<Extents...>> : std::true_type
  {
  };

}// namespace detail

/// @brief A vector in a formula: an argument of a function, or a result such as a gradient.
///
/// As a parameter of a lambda, a `Vec` is a vector of variables. `vec` and
/// `gradient` make others. A component, as in `x(i)` or `x(0)`, is an `Expr`.
///
/// A `Vec` is a formula and holds no numbers. It follows the rules of `Expr`: it
/// is trivially copyable, and valid only while the lambda that received
/// its variables runs. One without variables, such as the result of
/// `rates(Expr{ 300 })`, is a constant. It contains the formula of its components,
/// with the same limit of 64 parts, and is valid as long as the tables in it.
///
/// A function that takes or returns a `Vec` can be inserted into other formulas,
/// and called with numbers: with a view of run-time data in its place, and with a
/// `std::array` as its result, see `Function`.
///
/// The size is part of the type, so mixing up vectors of different sizes, as in
/// `dot` of a `Vec<3>` and a `Vec<4>`, does not compile. There is no arithmetic on
/// whole vectors: write `vec<3>(i, x(i) + 2 * y(i))`.
///
/// @code
/// constexpr auto norm = function([](Vec<3> x, Index i) { return sqrt(sum(i, x(i) * x(i))); });
/// @endcode
///
/// @tparam Size The number of components, at least 1.
template<std::size_t Size>
  requires(Size > 0)
class Vec
{
public:
  /// @brief Creates a constant vector, as `Expr{ 2 }` does for a number.
  ///
  /// It is rarely needed: `dot` and a function that is called with symbols accept
  /// a `Table` in place of a `Vec`.
  /// @param table The components. It is referred to and not copied, see `Table`.
  explicit constexpr Vec([[maybe_unused]] const Table<Size> &table)
  {
    std::abort();// STUB(#11)
  }

  /// @brief Rejects a temporary table, which would be gone before the vector is used.
  /// @param table The table.
  explicit Vec(const Table<Size> &&table) = delete;

  /// @brief Selects a component, as in `x(i)`, `x(i + 1)` or `x(0)`.
  /// @param position An `Index` or an integer, counted from 0.
  /// @return The component.
  /// @throws expression_error for a mistake, as listed for `Index`.
  template<detail::subscript Subscript>
  [[nodiscard]] constexpr Expr operator()([[maybe_unused]] Subscript position) const
  {
    static_cast<void>(this);
    std::abort();// STUB(#11)
  }
};

/// @brief A matrix in a formula: an argument of a function, or a result such as a Hessian.
///
/// It follows the rules of `Vec`. An entry, as in `m(i, j)`, `m(i, 0)` or `m(0, 1)`,
/// is an `Expr`. Products are written with indices: component i of a matrix times
/// a vector is `sum(j, m(i, j) * x(j))`.
///
/// A `Mat` always stands for all of its entries. A symmetric one has no type
/// of its own, see `hessian`.
///
/// @code
/// constexpr auto form = function([](Mat<3, 3> m, Vec<3> x, Index i, Index j) { return sum(i, j, x(i) * m(i, j) *
/// x(j));
/// });
/// @endcode
///
/// @tparam Rows The number of rows, at least 1.
/// @tparam Columns The number of columns, at least 1.
template<std::size_t Rows, std::size_t Columns>
  requires(Rows > 0 && Columns > 0)
class Mat
{
public:
  /// @brief Creates a constant matrix, as `Expr{ 2 }` does for a number.
  /// @param table The entries. It is referred to and not copied, see `Table`.
  explicit constexpr Mat([[maybe_unused]] const Table<Rows, Columns> &table)
  {
    std::abort();// STUB(#17)
  }

  /// @brief Rejects a temporary table, which would be gone before the matrix is used.
  /// @param table The table.
  explicit Mat(const Table<Rows, Columns> &&table) = delete;

  /// @brief Selects an entry, as in `m(i, j)` or `m(0, j)`.
  /// @param row An `Index` or an integer, counted from 0.
  /// @param column An `Index` or an integer, counted from 0.
  /// @return The entry.
  /// @throws expression_error for a mistake, as listed for `Index`.
  template<detail::subscript Row, detail::subscript Column>
  [[nodiscard]] constexpr Expr operator()([[maybe_unused]] Row row, [[maybe_unused]] Column column) const
  {
    static_cast<void>(this);
    std::abort();// STUB(#17)
  }
};

/// @brief Asks for the terms of an index to be written out one by one, instead of a loop.
///
/// Give the result to `sum`, `prod` or `vec` in place of the index. Inside the
/// term, write the index itself.
///
/// This is for sparse tables, such as the coefficients of chemical reactions.
/// In each term the entries of the tables are known numbers, so a term with
/// the coefficient 0 disappears, with everything that only it needs, and so do
/// its derivatives. For that, every index of the table has to be written out or be
/// a fixed number. A power whose exponent is a whole number then
/// needs only multiplications and divisions, as with an exact integer,
/// although a table holds `double`s. An entry outside the domain of a function is
/// a mistake here, see `Table`.
///
/// **Using the vector.** `vec<N>(unroll(i), ...)` has a formula of its own for each
/// component and is used like any other vector. A sum, product or `vec` whose term
/// subscripts it with the index, also shifted, is written out too, as if that index
/// were marked with `unroll`. The same goes for `sum` and `dot` of the vector, and for
/// the sums of a function that it is inserted into. With `production` from the
/// example, `sum(i, mass(i) * production(rate)(i))` has no term for a component that
/// is always 0.
///
/// **Derivatives.** A `gradient`, `jacobian` or `hessian` by `x` is written out if the
/// formula that it differentiates was built with a written-out sum, product or
/// vector in which `x` occurs, even if that part cancels. A `jacobian` is also written
/// out if its vector is. Fixed subscripts alone, as in `x(0) * x(0)`, do not cause it.
///
/// With `x` of size N, a written-out `gradient(f, x)` means the same as
/// `vec<N>(unroll(i), diff(f, x(i)))`, and any other the same as
/// `vec<N>(i, diff(f, x(i)))`. The matrices follow this rule with both of their
/// indices. So a written-out derivative needs no operations for an entry that is
/// always 0, and has the rules above for tables and for sums over it.
///
/// The compile time and the size of the program grow with the number of terms that
/// remain. Without `unroll` they do not depend on the number of components.
///
/// @code
/// constexpr Table<3, 2> formed{ { -1, 0 }, { 1, -2 }, { 0, 1 } };  // by species and reaction
/// constexpr auto production = function([](Vec<2> rate, Index i, Index r) {
///   return vec<3>(unroll(i), sum(unroll(r), formed(i, r) * rate(r)));  // { -rate0, rate0 - 2*rate1, rate1 }
/// });
/// @endcode
///
/// @param index The index, not shifted.
/// @return The index, marked for `sum`, `prod` or `vec`.
/// @throws expression_error if the index is shifted.
[[nodiscard]] constexpr Unrolled unroll([[maybe_unused]] Index index)
{
  std::abort();// STUB(#32)
}

/// @brief Adds up a term for all values of an index.
///
/// The index gets its range from the subscripts in the term, see `Index`. If no
/// value is left, as for `x(i + 1)` with a single component, the sum is 0. The
/// order of the additions is not specified.
///
/// @code
/// constexpr auto squares = function([](Vec<3> x, Index i) { return sum(i, x(i) * x(i)); });
/// @endcode
///
/// @param index The index, not shifted.
/// @param term The term, which has a subscript with the index.
/// @return The sum, which no longer depends on the index.
/// @throws expression_error for a mistake, as listed for `Index`.
[[nodiscard]] constexpr Expr sum([[maybe_unused]] Index index, [[maybe_unused]] Expr term)
{
  std::abort();// STUB(#11)
}

/// @brief Adds up a term for all pairs of values of two indices, like `sum(first, sum(second, term))`.
///
/// @code
/// constexpr Table<2, 2> attraction{ { 1.0, 0.5 }, { 0.5, 2.0 } };
/// constexpr auto mixture =
///   function([](Vec<2> x, Index i, Index j) { return sum(i, j, x(i) * x(j) * attraction(i, j)); });
/// @endcode
///
/// @param first One index, not shifted.
/// @param second Another index, not shifted.
/// @param term The term, which has subscripts with both indices.
/// @return The sum, which no longer depends on the indices.
/// @throws expression_error if both indices are the same, or for another mistake, as listed for `Index`.
[[nodiscard]] constexpr Expr
  sum([[maybe_unused]] Index first, [[maybe_unused]] Index second, [[maybe_unused]] Expr term)
{
  std::abort();// STUB(#11)
}

/// @brief Adds up a term for all values of an index, written out one by one.
///
/// @code
/// constexpr Table<4> sparse{ 0, 3, 0, 1 };
/// constexpr auto total = function([](Vec<4> x, Index i) { return sum(unroll(i), sparse(i) * x(i)); });  // 3*x1 + x3
/// @endcode
///
/// @param index The index, from `unroll`.
/// @param term The term, which has a subscript with the index.
/// @return The sum, which no longer depends on the index.
/// @throws expression_error for a mistake, as listed for `Index`.
[[nodiscard]] constexpr Expr sum([[maybe_unused]] Unrolled index, [[maybe_unused]] Expr term)
{
  std::abort();// STUB(#32)
}

/// @brief Adds up the components of a vector.
///
/// @code
/// constexpr auto total = function([](Vec<3> x) { return sum(x); });
/// @endcode
///
/// @param vector The vector.
/// @return The sum.
template<std::size_t Size> [[nodiscard]] constexpr Expr sum([[maybe_unused]] Vec<Size> vector)
{
  std::abort();// STUB(#11)
}

/// @brief Adds up the entries of a table with an execution policy, as `std::reduce` does.
///
/// At run time, the policy decides how: `std::execution::seq`, `unseq`, `par`,
/// `par_unseq` or another policy of the standard library. While compiling, it has
/// no effect, so the call is also a constant expression.
///
/// The order of the additions is unspecified, as for `std::reduce`. So the last
/// digits of the sum can differ between policies, and between a constant and the
/// same call at run time.
///
/// Whether `par` and `par_unseq` use several threads is up to the standard library.
/// libstdc++ needs TBB for it, which it finds while compiling, and otherwise adds
/// the entries one after the other; the program is correct either way. A table is
/// rarely large enough for threads to pay off.
///
/// @code
/// constexpr Table<3> parts{ 1, 2, 3 };
/// static_assert(sum(std::execution::par, parts) == 6.0);
/// const double total = sum(std::execution::unseq, parts);  // 6.0, may be vectorized
/// @endcode
///
/// @param policy The execution policy.
/// @param table The table.
/// @return The sum, which is a number and can be used anywhere.
template<detail::execution_policy Policy, std::size_t Size>
[[nodiscard]] constexpr double sum(Policy &&policy, const Table<Size> &table)
{
  const std::span entries{ table.data(), Size };
  if consteval { return std::reduce(entries.begin(), entries.end(), 0.0); }
  return std::reduce(std::forward<Policy>(policy), entries.begin(), entries.end(), 0.0);
}

/// @brief Adds up the entries of a table, as `sum(std::execution::seq, table)` does.
///
/// @code
/// constexpr Table<3> parts{ 1, 2, 3 };
/// static_assert(sum(parts) == 6.0);
/// @endcode
///
/// @param table The table.
/// @return The sum, which is a number and can be used anywhere.
template<std::size_t Size> [[nodiscard]] constexpr double sum(const Table<Size> &table)
{ return sum(std::execution::seq, table); }

/// @brief Multiplies two vectors component by component and adds up the products.
///
/// @code
/// constexpr auto squares = function([](Vec<3> x) { return dot(x, x); });
/// @endcode
///
/// @param lhs The first vector.
/// @param rhs The second vector, of the same size.
/// @return The sum of the products.
/// @throws expression_error if the vectors belong to different functions.
template<std::size_t Size>
[[nodiscard]] constexpr Expr dot([[maybe_unused]] Vec<Size> lhs, [[maybe_unused]] Vec<Size> rhs)
{
  std::abort();// STUB(#11)
}

/// @brief Weights the components of a vector with the entries of a table and adds them up.
///
/// @code
/// constexpr Table<3> covolume{ 1.0, 2.0, 4.0 };
/// constexpr auto mixture = function([](Vec<3> x) { return dot(x, covolume); });
/// @endcode
///
/// @param lhs The vector.
/// @param rhs The table, of the same size. It is referred to and not copied.
/// @return The sum of the products.
template<std::size_t Size>
[[nodiscard]] constexpr Expr dot([[maybe_unused]] Vec<Size> lhs, [[maybe_unused]] const Table<Size> &rhs)
{
  std::abort();// STUB(#11)
}

/// @brief Rejects a temporary table, which would be gone before the formula is used.
///
/// @code
/// constexpr Table<3> covolume{ 1.0, 2.0, 4.0 };  // give the table a name instead
/// constexpr auto mixture = function([](Vec<3> x) { return dot(x, covolume); });
/// @endcode
///
/// @param lhs The vector.
/// @param rhs The table.
template<std::size_t Size> void dot(Vec<Size> lhs, const Table<Size> &&rhs) = delete;

/// @brief Weights the components of a vector with the entries of a table and adds them up.
///
/// @code
/// constexpr Table<3> covolume{ 1.0, 2.0, 4.0 };
/// constexpr auto mixture = function([](Vec<3> x) { return dot(covolume, x); });
/// @endcode
///
/// @param lhs The table. It is referred to and not copied.
/// @param rhs The vector, of the same size.
/// @return The sum of the products.
template<std::size_t Size>
[[nodiscard]] constexpr Expr dot([[maybe_unused]] const Table<Size> &lhs, [[maybe_unused]] Vec<Size> rhs)
{
  std::abort();// STUB(#11)
}

/// @brief Rejects a temporary table, which would be gone before the formula is used.
///
/// @code
/// constexpr Table<3> covolume{ 1.0, 2.0, 4.0 };  // give the table a name instead
/// constexpr auto mixture = function([](Vec<3> x) { return dot(covolume, x); });
/// @endcode
///
/// @param lhs The table.
/// @param rhs The vector.
template<std::size_t Size> void dot(const Table<Size> &&lhs, Vec<Size> rhs) = delete;

/// @brief Multiplies two tables entry by entry and adds up the products with an execution policy, as
/// `std::transform_reduce` does.
///
/// The policy has the same effect as for `sum` of a table: none while compiling,
/// and at run time it decides how the products are added up, in an unspecified
/// order.
///
/// @code
/// constexpr Table<3> feed{ 0.5, 0.25, 0.25 };
/// constexpr Table<3> covolume{ 1.0, 2.0, 4.0 };
/// static_assert(dot(std::execution::par_unseq, feed, covolume) == 2.0);
/// const double mean = dot(std::execution::unseq, feed, covolume);  // 2.0
/// @endcode
///
/// @param policy The execution policy.
/// @param lhs The first table.
/// @param rhs The second table, of the same size.
/// @return The sum of the products, which is a number and can be used anywhere.
template<detail::execution_policy Policy, std::size_t Size>
[[nodiscard]] constexpr double dot(Policy &&policy, const Table<Size> &lhs, const Table<Size> &rhs)
{
  const std::span left{ lhs.data(), Size };
  const std::span right{ rhs.data(), Size };
  if consteval { return std::transform_reduce(left.begin(), left.end(), right.begin(), 0.0); }
  return std::transform_reduce(std::forward<Policy>(policy), left.begin(), left.end(), right.begin(), 0.0);
}

/// @brief Multiplies two tables entry by entry and adds up the products, as `dot(std::execution::seq, lhs, rhs)`
/// does.
///
/// @code
/// constexpr Table<3> feed{ 0.5, 0.25, 0.25 };
/// constexpr Table<3> covolume{ 1.0, 2.0, 4.0 };
/// static_assert(dot(feed, covolume) == 2.0);
/// @endcode
///
/// @param lhs The first table.
/// @param rhs The second table, of the same size.
/// @return The sum of the products, which is a number and can be used anywhere.
template<std::size_t Size> [[nodiscard]] constexpr double dot(const Table<Size> &lhs, const Table<Size> &rhs)
{ return dot(std::execution::seq, lhs, rhs); }

/// @brief Multiplies a factor for all values of an index.
///
/// The index gets its range as in `sum`. If no value is left, the product is 1.
/// Derivatives are correct also where a factor is 0 at run time.
///
/// @code
/// constexpr auto product = function([](Vec<3> x, Index i) { return prod(i, x(i)); });
/// @endcode
///
/// @param index The index, not shifted.
/// @param factor The factor, which has a subscript with the index.
/// @return The product, which no longer depends on the index.
/// @throws expression_error for a mistake, as listed for `Index`.
[[nodiscard]] constexpr Expr prod([[maybe_unused]] Index index, [[maybe_unused]] Expr factor)
{
  std::abort();// STUB(#32)
}

/// @brief Multiplies a factor for all values of an index, written out one by one.
///
/// @code
/// constexpr Table<3> order{ 2, 0, 1 };
/// constexpr auto rate = function([](Vec<3> x, Index i) { return prod(unroll(i), pow(x(i), order(i))); });  // x0*x0*x2
/// @endcode
///
/// @param index The index, from `unroll`.
/// @param factor The factor, which has a subscript with the index.
/// @return The product, which no longer depends on the index.
/// @throws expression_error for a mistake, as listed for `Index`.
[[nodiscard]] constexpr Expr prod([[maybe_unused]] Unrolled index, [[maybe_unused]] Expr factor)
{
  std::abort();// STUB(#32)
}

/// @brief Makes a vector from a formula for its components: `vec<Size>(i, element)(i)` is `element`.
///
/// The size has to be written, because it is part of the type and an index does
/// not have it in its type. It has to be the number of values that the index has in
/// `element`, see "Range" at `Index`: `vec<2>(i, x(i + 1) - x(i))` for a `Vec<3>`. An
/// element without a subscript with the index, as in `vec<3>(i, t)`, is the same
/// for every component.
///
/// When the vector is subscripted, it counts as one of this size, whatever the
/// sizes in `element` were. With `d` for the differences above, `sum(i, h(i) * d(i))`
/// needs a `Vec<2>` for `h`.
///
/// @code
/// constexpr Table<2> activation{ 1000.0, 2000.0 };
/// constexpr auto factors =
///   function([](Expr temperature, Index r) { return vec<2>(r, exp(-activation(r) / temperature)); });
/// @endcode
///
/// @tparam Size The number of components.
/// @param index The index, not shifted.
/// @param element The component for that index: an expression or a number.
/// @return The vector, which no longer depends on the index.
/// @throws expression_error if `Size` is not the number of values of the index,
/// if the index cannot be 0 in the element, as with `x(i - 1)`, or for
/// another mistake, as listed for `Index`.
template<std::size_t Size, expression_like Element>
[[nodiscard]] constexpr Vec<Size> vec([[maybe_unused]] Index index, [[maybe_unused]] Element element)
{
  std::abort();// STUB(#15)
}

/// @brief Makes a vector with a formula of its own for each component.
///
/// Each component is simplified by itself, for a vector that is computed from a
/// sparse table. `unroll` describes this and how such a vector is used.
///
/// @code
/// constexpr Table<3> sparse{ 0, 3, 1 };
/// constexpr auto scaled = function([](Vec<3> x, Index i) { return vec<3>(unroll(i), sparse(i) * x(i)); });
/// @endcode
///
/// @tparam Size The number of components.
/// @param index The index, from `unroll`.
/// @param element The component for that index: an expression or a number.
/// @return The vector, which no longer depends on the index.
/// @throws expression_error for the same mistakes as with an `Index`.
template<std::size_t Size, expression_like Element>
[[nodiscard]] constexpr Vec<Size> vec([[maybe_unused]] Unrolled index, [[maybe_unused]] Element element)
{
  std::abort();// STUB(#32)
}

}// namespace fluxion

#endif

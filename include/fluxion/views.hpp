#ifndef FLUXION_VIEWS_HPP
#define FLUXION_VIEWS_HPP

/// @file
/// @brief Views of run-time data: how vectors and matrices of numbers go into a call and results come out.
///
/// A view refers to numbers that you own. It holds a pointer and the
/// sizes, never a copy, so it is cheap to make and to pass by value.
///
/// | Data | View |
/// | --- | --- |
/// | contiguous vector, such as `std::array` or a C array | `std::span<T, N>`; converts implicitly |
/// | anything else contiguous with `data()` and `size()`, such as a `std::vector` | `view<N>(x)` |
/// | a vector with gaps, such as a row of a column-major matrix | `StridedView<T, N>` |
/// | matrix | `MatrixView<T, R, C, Layout>`, or `std::mdspan` where the library has it, see `MatrixView` |
///
/// Fluxion's own views are subscripted with parentheses, as `Vec`, `Mat` and
/// `Table` are: `v(i)` and `m(i, j)`. `std::span` keeps its `s[i]`, and
/// `std::mdspan` its `m[i, j]`.
///
/// A view of `const` numbers is an argument. One of numbers that are not
/// `const` can also take results, see `Function::into`.
///
/// A call reads and writes a view only while it runs, and `Function::bind`
/// copies the values it needs. So a view never has to outlive the call that it
/// is passed to.

#include <concepts>
#include <cstddef>
#include <cstdlib>
#include <span>
#include <type_traits>
#include <utility>
#include <version>

#ifdef __cpp_lib_mdspan
#include <mdspan>
#endif

namespace fluxion {

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief A type whose `data()` points to its numbers and whose `size()` counts them.
  template<class T>
  concept sized_data = requires(T &data) {
    requires std::is_pointer_v<decltype(data.data())>;
    { data.size() } -> std::integral;
  };

  /// @brief The type of the numbers that `data()` of a `T` points to, `const` if they are.
  template<sized_data T> using DataElement = std::remove_pointer_t<decltype(std::declval<T &>().data())>;

}// namespace detail

/// @brief A vector view of numbers that are a fixed distance apart, such as a row of a column-major matrix.
///
/// Component i is at `first + i * stride`. With a stride of 1, it is the same as
/// a `std::span`, which is quicker to use.
///
/// Make one explicitly: unlike contiguous data, nothing converts to it
/// implicitly. It refers to the numbers and does not copy them; they are owned by
/// the caller and have to exist as long as the view is used.
///
/// @code
/// // Row 1 of a column-major 3 x 3 matrix, whose columns are 3 numbers apart
/// const fluxion::StridedView<const double, 3> row{ &matrix(1, 0), 3 };
/// const double result = norm(row);
/// @endcode
///
/// @tparam T The type of the numbers, `const` for an argument.
/// @tparam Size The number of components, at least 1.
template<class T, std::size_t Size>
  requires(Size > 0)
class StridedView
{
public:
  /// @brief Makes a view of `Size` numbers.
  /// @param first The first number.
  /// @param stride The distance between two components, counted in numbers, at least 1.
  /// @throws std::invalid_argument if `stride` is 0.
  explicit constexpr StridedView([[maybe_unused]] T *first, [[maybe_unused]] std::size_t stride)
  {
    std::abort();// STUB(#12)
  }

  /// @brief Selects a component.
  /// @param position The component, counted from 0 and less than `Size`; not checked.
  /// @return The number.
  [[nodiscard]] constexpr T &operator()([[maybe_unused]] std::size_t position) const noexcept
  {
    static_cast<void>(this);
    std::abort();// STUB(#12)
  }

  /// @brief The first component.
  /// @return A pointer to it.
  [[nodiscard]] constexpr T *data() const noexcept { return first_; }

  /// @brief The distance between two components.
  /// @return The distance, counted in numbers.
  [[nodiscard]] constexpr std::size_t stride() const noexcept { return stride_; }

  /// @brief The number of components.
  /// @return `Size`.
  [[nodiscard]] static constexpr std::size_t size() noexcept { return Size; }

private:
  T *first_{};
  std::size_t stride_{};
};

/// @brief The layout of a matrix whose rows follow each other in memory, as in C++ arrays and `Table`.
///
/// It is the default layout of `MatrixView`.
///
/// @code
/// const std::array<double, 6> numbers{ 1, 2, 3, 4, 5, 6 };
/// const fluxion::MatrixView<const double, 2, 3, fluxion::row_major> rows{ numbers.data() };  // rows(1, 0) is 4
/// @endcode
struct row_major
{
};

/// @brief The layout of a matrix whose columns follow each other in memory, as in Fortran and LAPACK.
///
/// @code
/// dense::Matrix<components, components> hessian{};  // stores one column after the other
/// const fluxion::MatrixView<double, components, components, fluxion::column_major> output{ hessian.data() };
/// @endcode
struct column_major
{
};

/// @brief The layout of a matrix with any distance between rows and between columns.
///
/// It describes, for example, a block of a larger matrix: in a column-major
/// matrix with 10 rows, the distance between rows is 1 and the one between
/// columns 10.
///
/// @code
/// const fluxion::MatrixView<double, 3, 3, fluxion::strided> block{ &large(2, 4), { .row = 1, .column = 10 } };
/// @endcode
struct strided
{
};

/// @brief The distances between the rows and between the columns of a matrix, counted in numbers.
///
/// @code
/// constexpr fluxion::Strides column_major_3x3{ .row = 1, .column = 3 };
/// @endcode
struct Strides
{
  std::size_t row = 0;///< from an entry to the one in the next row
  std::size_t column = 0;///< from an entry to the one in the next column
};

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief One of the layouts of a matrix.
  template<class Layout>
  concept matrix_layout =
    std::same_as<Layout, row_major> || std::same_as<Layout, column_major> || std::same_as<Layout, strided>;

}// namespace detail

/// @brief A view of a matrix of numbers: an argument of a call, or an output of `Function::into`.
///
/// It refers to the numbers and does not copy them; they are owned by the caller
/// and have to exist as long as the view is used. The sizes are part of the type,
/// so a matrix of the wrong size does not compile. Entry (i, j) is at
/// `data + i * strides().row + j * strides().column`.
///
/// **`std::mdspan`** is accepted in place of a `MatrixView` where the standard
/// library has it, that is, where `__cpp_lib_mdspan` is defined: as an argument,
/// and if its numbers are not `const`, as an output of `Function::into`. Its sizes
/// have to be known while compiling, at least 1, as in `std::extents<int, 3, 3>`;
/// its layout `std::layout_right`, `std::layout_left` or `std::layout_stride`;
/// and its accessor `std::default_accessor`. Any other `std::mdspan` does not
/// compile. Fluxion needs no `<mdspan>`, and includes it only where it exists.
///
/// @code
/// dense::Matrix<components, components> hessian{};  // stores one column after the other
/// using ColumnMajor = fluxion::MatrixView<double, components, components, fluxion::column_major>;
/// curvature.into(temperature, amounts, ColumnMajor{ hessian.data() });
/// @endcode
///
/// @tparam T The type of the numbers, `const` for an argument.
/// @tparam Rows The number of rows, at least 1.
/// @tparam Columns The number of columns, at least 1.
/// @tparam Layout `row_major` (the default), `column_major` or `strided`.
template<class T, std::size_t Rows, std::size_t Columns, class Layout = row_major>
  requires(Rows > 0 && Columns > 0 && detail::matrix_layout<Layout>)
class MatrixView
{
public:
  /// @brief Makes a view of `Rows * Columns` adjacent numbers, in the order of the layout.
  /// @param data The first number.
  explicit constexpr MatrixView([[maybe_unused]] T *data) noexcept
    requires(!std::same_as<Layout, strided>)
  {
    std::abort();// STUB(#12)
  }

  /// @brief Makes a view with the given distances.
  /// @param data The entry in row 0 and column 0.
  /// @param strides The distances between the rows and between the columns.
  /// @throws std::invalid_argument if a distance is 0.
  explicit constexpr MatrixView([[maybe_unused]] T *data, [[maybe_unused]] Strides strides)
    requires std::same_as<Layout, strided>
  {
    std::abort();// STUB(#12)
  }

  /// @brief Selects an entry.
  /// @param row The row, counted from 0 and less than `Rows`; not checked.
  /// @param column The column, counted from 0 and less than `Columns`; not checked.
  /// @return The number.
  [[nodiscard]] constexpr T &operator()([[maybe_unused]] std::size_t row,
    [[maybe_unused]] std::size_t column) const noexcept
  {
    static_cast<void>(this);
    std::abort();// STUB(#12)
  }

  /// @brief The entry in row 0 and column 0.
  /// @return A pointer to it.
  [[nodiscard]] constexpr T *data() const noexcept { return data_; }

  /// @brief The distances between the rows and between the columns.
  /// @return The distances: `{ Columns, 1 }` for `row_major` and `{ 1, Rows }` for `column_major`.
  [[nodiscard]] constexpr Strides strides() const noexcept { return strides_; }

  /// @brief The number of rows.
  /// @return `Rows`.
  [[nodiscard]] static constexpr std::size_t rows() noexcept { return Rows; }

  /// @brief The number of columns.
  /// @return `Columns`.
  [[nodiscard]] static constexpr std::size_t columns() noexcept { return Columns; }

private:
  T *data_{};
  Strides strides_{};
};

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief What Fluxion knows of a type as a view of a matrix: that it is none.
  ///
  /// @code
  /// static_assert(!MatrixData<std::array<double, 9>>::matrix);
  /// @endcode
  template<class T> struct MatrixData
  {
    static constexpr bool matrix = false;///< whether `T` is a view of a matrix that a call takes
  };

  /// @brief A `MatrixView` is a view of a matrix.
  ///
  /// @code
  /// static_assert(MatrixData<MatrixView<const double, 2, 3>>::columns == 3);
  /// @endcode
  template<class T, std::size_t Rows, std::size_t Columns, class Layout>
  struct MatrixData<MatrixView<T, Rows, Columns, Layout>>
  {
    static constexpr bool matrix = true;///< it is one
    using element = T;///< the type of the entries, `const` for an argument
    static constexpr std::size_t rows = Rows;///< the number of rows
    static constexpr std::size_t columns = Columns;///< the number of columns
  };

#ifdef __cpp_lib_mdspan
  /// @brief A layout of `std::mdspan` that Fluxion takes.
  template<class Layout>
  concept mdspan_layout = std::same_as<Layout, std::layout_right> || std::same_as<Layout, std::layout_left>
                          || std::same_as<Layout, std::layout_stride>;

  /// @brief A `std::mdspan` is a view of a matrix if it has two sizes known while compiling, one of the layouts
  /// `mdspan_layout` and the accessor `std::default_accessor`.
  ///
  /// @code
  /// static_assert(MatrixData<std::mdspan<double, std::extents<int, 2, 3>, std::layout_left>>::rows == 2);
  /// @endcode
  template<class T, class Index, std::size_t Rows, std::size_t Columns, class Layout>
    requires(
      Rows != std::dynamic_extent && Columns != std::dynamic_extent && Rows > 0 && Columns > 0 && mdspan_layout<Layout>)
  struct MatrixData<std::mdspan<T, std::extents<Index, Rows, Columns>, Layout, std::default_accessor<T>>>
  {
    static constexpr bool matrix = true;///< it is one
    using element = T;///< the type of the entries, `const` for an argument
    static constexpr std::size_t rows = Rows;///< the number of rows
    static constexpr std::size_t columns = Columns;///< the number of columns
  };
#endif

  /// @brief A view of a matrix that a call takes: a `MatrixView`, or a `std::mdspan` as `MatrixView` describes.
  template<class T>
  concept matrix_view = MatrixData<T>::matrix;

  /// @brief Whether a type is a `StridedView`.
  ///
  /// @code
  /// static_assert(!IsStridedView<std::span<const double, 3>>::value);
  /// @endcode
  template<class T> struct IsStridedView : std::false_type
  {
  };

  /// @brief A `StridedView` is one.
  ///
  /// @code
  /// static_assert(IsStridedView<StridedView<const double, 3>>::value);
  /// @endcode
  template<class T, std::size_t Size> struct IsStridedView<StridedView<T, Size>> : std::true_type
  {
  };

  /// @brief One of Fluxion's own views that are not contiguous vectors, which `view` does not take.
  template<class T>
  concept own_view = IsStridedView<T>::value || matrix_view<T>;

}// namespace detail

/// @brief Makes a vector view of contiguous data with `data()` and `size()`, such as a `std::vector`.
///
/// The result is the same as `std::span<T, Size>{ x.data(), Size }`: it refers
/// to the numbers of `x` and does not copy them. It is an argument of a call, and
/// if the numbers are not `const`, also an output of `Function::into`.
///
/// **Calling `view` states that the data is contiguous**: `x.data()` points to
/// `x.size()` numbers that are adjacent in memory. Fluxion cannot check this.
/// A row of a column-major matrix also has `data()` and `size()`, but its numbers
/// are not adjacent; use a `StridedView` for it. A contiguous range of a known size, such
/// as `std::array`, converts to a view without `view`.
///
/// **Fluxion's own views are not taken**: a `StridedView`, which has `data()` and
/// `size()` but gaps between its numbers, and a `MatrixView`. A call takes them as
/// they are.
///
/// **The size is checked at run time**, once, when the view is made. This costs one
/// comparison, outside of the evaluation itself.
///
/// The view is valid as long as the numbers of `x`, which the caller owns. `x` may
/// be a temporary that refers to them, such as a column of a matrix. A view of a
/// temporary that owns them, such as a returned vector, is valid only until the end
/// of the statement, which is enough for a call.
///
/// @code
/// const std::vector<double> amounts{ 0.7, 0.2, 0.1 };
/// const double result = mixture(300.0, fluxion::view<3>(amounts));
/// @endcode
///
/// @tparam Size The number of components that the view has.
/// @param data The data, which has `data()` and `size()`.
/// @return The view, of `const` numbers if `data()` returns a pointer to `const`.
/// @throws std::invalid_argument if `data.size()` is not `Size`.
template<std::size_t Size, class Data>
  requires detail::sized_data<std::remove_reference_t<Data>> && (!detail::own_view<std::remove_cvref_t<Data>>)
[[nodiscard]] constexpr std::span<detail::DataElement<std::remove_reference_t<Data>>, Size> view(
  [[maybe_unused]] Data &&data)
{
  std::abort();// STUB(#12)
}

}// namespace fluxion

#endif

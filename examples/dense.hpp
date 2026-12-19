#ifndef DENSE_HPP
#define DENSE_HPP

// Stands in for a linear algebra library, which Fluxion does not know about. As
// in many of them, a vector and a column of a matrix have data() and a size()
// that is signed, and matrices are column-major.

#include <array>
#include <cstddef>
#include <span>

namespace dense {

using Index = std::ptrdiff_t;// the library's signed index

// A part of a matrix: it refers to the numbers of the matrix
template<class T> class Block
{
public:
  explicit Block(std::span<T> numbers) : numbers_{ numbers } {}
  [[nodiscard]] T *data() const { return numbers_.data(); }
  [[nodiscard]] Index size() const { return static_cast<Index>(numbers_.size()); }

private:
  std::span<T> numbers_;
};

// A vector of a size known while compiling
template<std::size_t Size> class Vector
{
public:
  explicit Vector(const std::array<double, Size> &numbers) : numbers_{ numbers } {}
  [[nodiscard]] const double *data() const { return numbers_.data(); }
  [[nodiscard]] double *data() { return numbers_.data(); }
  [[nodiscard]] static Index size() { return static_cast<Index>(Size); }
  [[nodiscard]] double operator()(Index position) const { return numbers_.at(static_cast<std::size_t>(position)); }

private:
  std::array<double, Size> numbers_;
};

// A matrix of sizes known while compiling, which stores one column after the other
template<std::size_t Rows, std::size_t Columns> class Matrix
{
public:
  Matrix() = default;
  explicit Matrix(const std::array<double, Rows * Columns> &by_column) : numbers_{ by_column } {}
  [[nodiscard]] double *data() { return numbers_.data(); }
  [[nodiscard]] static Index outerStride() { return static_cast<Index>(Rows); }
  [[nodiscard]] double &operator()(Index row, Index column) { return numbers_.at(position(row, column)); }
  [[nodiscard]] Block<double> col(Index column)
  { return Block<double>{ std::span{ numbers_ }.subspan(start(column), Rows) }; }
  [[nodiscard]] Block<const double> col(Index column) const
  { return Block<const double>{ std::span{ numbers_ }.subspan(start(column), Rows) }; }

private:
  static std::size_t start(Index column) { return static_cast<std::size_t>(column) * Rows; }
  static std::size_t position(Index row, Index column) { return start(column) + static_cast<std::size_t>(row); }

  std::array<double, Rows * Columns> numbers_{};
};

}// namespace dense

#endif

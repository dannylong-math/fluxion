#ifndef FLUXION_EXECUTION_HPP
#define FLUXION_EXECUTION_HPP

/// @file
/// @brief `sum` and `dot` of tables with an execution policy of the standard library.
///
/// The overloads here take a policy of `<execution>` as their first argument,
/// as the standard algorithms do, and add up a table in parallel at run time.
/// Those without a policy, in `<fluxion/indexed.hpp>`, add up from the first
/// entry to the last.
///
/// **Where they exist.** The header needs a standard library that provides the
/// execution policies and says so with `__cpp_lib_execution` in `<version>`.
/// libstdc++ does. libc++ does not, up to at least version 22, also not with
/// `-fexperimental-library`; there the header stops with an error.
/// `<fluxion/fluxion.hpp>` includes it only where the policies exist. The rest
/// of Fluxion needs no `<execution>`, so it does not compile `<execution>`,
/// nor TBB's headers that libstdc++ includes from there.
///
/// **TBB.** Whether `par` and `par_unseq` use several threads is up to the
/// standard library. libstdc++ runs them on TBB whenever TBB's headers are
/// installed (it looks for `<tbb/tbb.h>`), and otherwise on the calling thread.
/// So with libstdc++ and TBB's headers installed, a program that runs `par` or
/// `par_unseq` must link TBB, in CMake `TBB::tbb`, or it fails to link. The
/// program is correct either way.

#include <fluxion/indexed.hpp>

#include <version>

#ifndef __cpp_lib_execution
#error "<fluxion/execution.hpp> needs the execution policies of the standard library (__cpp_lib_execution)"
#endif

#include <cstddef>
#include <execution>
#include <numeric>
#include <span>
#include <type_traits>
#include <utility>

namespace fluxion {

/// @brief Parts of the library that are not for users.
namespace detail {

  /// @brief An execution policy of the standard library, such as `std::execution::par`, also `const` or a reference.
  template<class Policy>
  concept execution_policy = std::is_execution_policy_v<std::remove_cvref_t<Policy>>;

}// namespace detail

/// @brief Adds up the entries of a table with an execution policy, as `std::reduce` does.
///
/// At run time, the policy decides how: `std::execution::seq`, `unseq`, `par`,
/// `par_unseq` or another policy of the standard library. The order of the
/// additions is unspecified, as for `std::reduce`, so the last digits of the sum
/// can differ between policies and from `sum(table)`.
///
/// While compiling, the policy has no effect: the call is a constant expression,
/// and its result is that of `sum(table)`, which adds from the first entry to the
/// last.
///
/// With libstdc++ and TBB's headers installed, a program that runs `par` or
/// `par_unseq` must link TBB (`TBB::tbb`); see the file's description. A table is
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
  if consteval { return sum(table); }
  const std::span entries{ table.data(), Size };
  return std::reduce(std::forward<Policy>(policy), entries.begin(), entries.end(), 0.0);
}

/// @brief Multiplies two tables entry by entry and adds up the products with an execution policy, as
/// `std::transform_reduce` does.
///
/// The policy has the same effect as for `sum` of a table. At run time it decides
/// how the products are added up, in an unspecified order. While compiling it has
/// none, and the result is that of `dot(lhs, rhs)`, which adds from the first
/// product to the last.
///
/// With libstdc++ and TBB's headers installed, a program that runs `par` or
/// `par_unseq` must link TBB (`TBB::tbb`); see the file's description.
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
  if consteval { return dot(lhs, rhs); }
  const std::span left{ lhs.data(), Size };
  const std::span right{ rhs.data(), Size };
  return std::transform_reduce(std::forward<Policy>(policy), left.begin(), left.end(), right.begin(), 0.0);
}

}// namespace fluxion

#endif

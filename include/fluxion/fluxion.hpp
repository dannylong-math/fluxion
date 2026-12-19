#ifndef FLUXION_FLUXION_HPP
#define FLUXION_FLUXION_HPP

/// @file
/// @brief Includes all of Fluxion, except for the optional `<fluxion/simd.hpp>`.
///
/// `<fluxion/execution.hpp>` is included only where the standard library has
/// execution policies (`__cpp_lib_execution`), as libstdc++ has and libc++ has not.

#include <fluxion/derivative.hpp>// IWYU pragma: export
#include <fluxion/expr.hpp>// IWYU pragma: export
#include <fluxion/function.hpp>// IWYU pragma: export
#include <fluxion/functions.hpp>// IWYU pragma: export
#include <fluxion/host_device.hpp>// IWYU pragma: export
#include <fluxion/indexed.hpp>// IWYU pragma: export
#include <fluxion/number.hpp>// IWYU pragma: export
#include <fluxion/options.hpp>// IWYU pragma: export
#include <fluxion/print.hpp>// IWYU pragma: export
#include <fluxion/views.hpp>// IWYU pragma: export

#include <version>

#ifdef __cpp_lib_execution
#include <fluxion/execution.hpp>// IWYU pragma: export
#endif

#endif

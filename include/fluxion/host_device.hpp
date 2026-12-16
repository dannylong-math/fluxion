#ifndef FLUXION_HOST_DEVICE_HPP
#define FLUXION_HOST_DEVICE_HPP

/// @file
/// @brief The macro that marks functions for use on a GPU.

/// @def FLUXION_HD
/// @brief Marks a function that can run on the host and on a GPU.
///
/// Expands to `__host__ __device__` when CUDA or HIP compiles the file, and to
/// nothing otherwise. Write it before the rest of the declaration:
///
/// @code
/// FLUXION_HD constexpr double twice(double x) { return 2.0 * x; }
/// @endcode
#if defined(__CUDACC__) || defined(__HIPCC__)
#define FLUXION_HD __host__ __device__
#else
#define FLUXION_HD
#endif

#endif

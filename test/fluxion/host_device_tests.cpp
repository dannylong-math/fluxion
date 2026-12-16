#include <boost/ut.hpp>

#include <fluxion/host_device.hpp>

namespace host_device_tests {
// Compiles only if FLUXION_HD can stand in front of a declaration.
FLUXION_HD [[nodiscard]] constexpr int twice(int x) noexcept { return x + x; }
}// namespace host_device_tests

namespace {
using namespace boost::ut;

const suite<"host_device"> host_device_suite = [] {
  "FLUXION_HD marks a function"_test = [] { expect(host_device_tests::twice(2) == 4_i); };
};
}// namespace

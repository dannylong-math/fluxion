#include <boost/ut.hpp>

#include <fluxion/fluxion.hpp>

// Its own block: clang-format sorts includes within a block, and the order
// of these two would change with the project's name.
#include <internal_use_only/config.hpp>

namespace fluxion_tests {
// Compiles only if FLUXION_HD can stand in front of a declaration.
FLUXION_HD [[nodiscard]] constexpr int twice(int x) noexcept { return x + x; }
}// namespace fluxion_tests

namespace {
using namespace boost::ut;

const suite<"fluxion"> fluxion_suite = [] {
  "the main header provides the library"_test = [] {
    expect(fluxion::Number{ 1 } + fluxion::Number{ 1 } == fluxion::Number{ 2 });
  };

  "FLUXION_HD marks a function"_test = [] { expect(fluxion_tests::twice(2) == 4_i); };

  "project version is configured"_test = [] { expect(not fluxion::cmake::project_version.empty()); };
};
}// namespace

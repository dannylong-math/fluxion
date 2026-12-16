#include <boost/ut.hpp>

#include <fluxion/fluxion.hpp>

// Its own block: clang-format sorts includes within a block, and the order
// of these two would change with the project's name.
#include <internal_use_only/config.hpp>

namespace {
using namespace boost::ut;

const suite<"fluxion"> fluxion_suite = [] {
  "the main header provides the library"_test = [] {
    expect(fluxion::Number{ 1 } + fluxion::Number{ 1 } == fluxion::Number{ 2 });
  };

  "project version is configured"_test = [] { expect(not fluxion::cmake::project_version.empty()); };
};
}// namespace

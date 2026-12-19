#include <boost/ut.hpp>

#include <fluxion/fluxion.hpp>

// Its own block: clang-format sorts includes within a block, and the order
// of these two would change with the project's name.
#include <internal_use_only/config.hpp>

#include <execution>

namespace {
using namespace boost::ut;

const suite<"fluxion"> fluxion_suite = [] {
  "the main header provides the library"_test = [] {
    expect(fluxion::Number{ 1 } + fluxion::Number{ 1 } == fluxion::Number{ 2 });
  };

  tag("fn:fluxion::sum") / "the main header provides the execution policies of the standard library"_test = [] {
    expect(fluxion::sum(std::execution::seq, fluxion::Table<2>{ 1, 2 }) == 3.0_d);
  };

  "project version is configured"_test = [] { expect(not fluxion::cmake::project_version.empty()); };
};
}// namespace

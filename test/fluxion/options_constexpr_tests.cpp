#include <boost/ut.hpp>

#include <fluxion/options.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>

#include "../static_expect.hpp"

namespace {
using namespace boost::ut;
using fluxion::OperationCosts;
using fluxion::Options;
using fluxion::detail::valid_costs;

const suite<"options_constexpr"> options_constexpr_suite = [] {
  tag("fn:fluxion::Options") / "the scratch memory is limited to 64 kB"_test = [] {
    constexpr std::size_t expected = 65536;
    STATIC_EXPECT(Options{}.scratch_limit == expected);
  };

  tag("fn:fluxion::Options") / "setting one member keeps the defaults of the others"_test = [] {
    constexpr double cost = 8;
    constexpr Options options{ .costs = { .exp = cost } };
    STATIC_EXPECT(options.costs.exp == cost);
    STATIC_EXPECT(options.costs.log == OperationCosts{}.log);
    STATIC_EXPECT(options.scratch_limit == Options{}.scratch_limit);
  };

  tag("fn:fluxion::OperationCosts") / "an addition is the unit"_test = [] { STATIC_EXPECT(OperationCosts{}.add == 1); };

  tag("fn:fluxion::detail::valid_costs") / "costs are finite and not negative"_test = [] {
    STATIC_EXPECT(valid_costs(OperationCosts{}));
    STATIC_EXPECT(valid_costs(OperationCosts{ .select = 0 }));
    STATIC_EXPECT(!valid_costs(OperationCosts{ .add = -1 }));
    STATIC_EXPECT(!valid_costs(OperationCosts{ .tanh = std::numeric_limits<double>::infinity() }));
    STATIC_EXPECT(!valid_costs(OperationCosts{ .exp = std::numeric_limits<double>::quiet_NaN() }));
    constexpr std::array invalid{
      OperationCosts{ .cbrt = -1 },
      OperationCosts{ .expm1 = -1 },
      OperationCosts{ .log1p = -1 },
    };
    STATIC_EXPECT(std::ranges::none_of(invalid, valid_costs));
  };
};
}// namespace

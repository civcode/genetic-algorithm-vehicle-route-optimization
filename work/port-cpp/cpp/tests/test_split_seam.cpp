#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <vector>

#include "vrp/vrp/split.hpp"

TEST_CASE("splitting seam exists and refuses to pretend it is implemented") {
  const vrp::Instance inst;
  const vrp::DistanceMatrix dist;
  const std::vector<vrp::NodeId> cyclic = {0, 1, 2, 0};
  const vrp::SplitOptions options{500, 0, true};
  REQUIRE_THROWS_AS(vrp::split_cyclic_sequence(inst, dist, cyclic, options), std::logic_error);
}

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "vrp/graph/matrix.hpp"
#include "vrp/graph/tour.hpp"

namespace {

// depot 0, stores 1..3
vrp::DistanceMatrix sample_matrix() {
  vrp::DistanceMatrix m(4);
  m.set(0, 1, 10.0); m.set(1, 0, 10.0);
  m.set(0, 2, 20.0); m.set(2, 0, 20.0);
  m.set(0, 3, 30.0); m.set(3, 0, 30.0);
  m.set(1, 2, 5.0);  m.set(2, 1, 5.0);
  m.set(2, 3, 6.0);  m.set(3, 2, 6.0);
  m.set(1, 3, 7.0);  m.set(3, 1, 7.0);
  return m;
}

}  // namespace

TEST_CASE("cyclic tour cost is depot closed like getTruckPathLength.m") {
  const vrp::DistanceMatrix m = sample_matrix();
  // 0 -> 1 -> 2 -> 3 -> 0 = 10 + 5 + 6 + 30
  REQUIRE(vrp::cyclic_tour_length_px(m, {1, 2, 3}) == Catch::Approx(51.0).margin(1e-12));
  // 0 -> 3 -> 2 -> 1 -> 0 = 30 + 6 + 5 + 10 (symmetric matrix, same cost)
  REQUIRE(vrp::cyclic_tour_length_px(m, {3, 2, 1}) == Catch::Approx(51.0).margin(1e-12));
  // 0 -> 1 -> 3 -> 2 -> 0 = 10 + 7 + 6 + 20
  REQUIRE(vrp::cyclic_tour_length_px(m, {1, 3, 2}) == Catch::Approx(43.0).margin(1e-12));
}

TEST_CASE("cyclic order validation rejects malformed permutations") {
  const vrp::DistanceMatrix m = sample_matrix();
  std::string error;
  REQUIRE(vrp::validate_cyclic_order(m, {1, 2, 3}, error));
  REQUIRE_FALSE(vrp::validate_cyclic_order(m, {0, 1, 2}, error));   // depot inside the order
  REQUIRE_FALSE(vrp::validate_cyclic_order(m, {1, 1, 2}, error));   // duplicate
  REQUIRE_FALSE(vrp::validate_cyclic_order(m, {1, 2}, error));      // incomplete
  REQUIRE_FALSE(vrp::validate_cyclic_order(m, {1, 2, 4}, error));   // unknown store
  REQUIRE_FALSE(error.empty());
}

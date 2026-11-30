#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;

#include <algorithm>
#include <cmath>
#include <vector>

#include "vrp/genetic/operators.hpp"
#include "vrp/graph/tour.hpp"
#include "vrp/graph/two_opt.hpp"
#include "vrp/io/csv.hpp"

namespace {

bool same_store_set(const std::vector<vrp::NodeId>& order, const std::vector<vrp::NodeId>& stores) {
  std::vector<vrp::NodeId> a = order;
  std::vector<vrp::NodeId> b = stores;
  std::sort(a.begin(), a.end());
  std::sort(b.begin(), b.end());
  return a == b;
}

}  // namespace

TEST_CASE("2-opt improves a hand-checkable tour") {
  // Depot 0 at x=0; stores at x = 1, 2, 3, 10. The tour 1 -> 10 -> 2 -> 3 costs
  // 10 + 8 + 1 + 3 = 22 px, while 1 -> 2 -> 3 -> 10 costs 1 + 1 + 7 + 10 = 19 px.
  const double x[5] = {0.0, 1.0, 2.0, 3.0, 10.0};
  vrp::DistanceMatrix dist(5);
  for (vrp::NodeId i = 0; i < 5; ++i) {
    for (vrp::NodeId j = 0; j < 5; ++j) dist.set(i, j, std::fabs(x[i] - x[j]));
  }
  const auto neighbours = vrp::build_neighbour_index(dist);
  const std::vector<vrp::NodeId> tour = {1, 4, 2, 3};

  const double before = vrp::path_length_px(dist, tour);
  REQUIRE(before == Approx(22.0).margin(1e-9));

  const vrp::TwoOptResult improved = vrp::two_opt_search(tour, before, dist, neighbours, 4);
  REQUIRE(same_store_set(improved.tour, {1, 2, 3, 4}));
  REQUIRE(improved.length_px <= before + 1e-12);
  REQUIRE(improved.length_px == Approx(vrp::path_length_px(dist, improved.tour)).margin(1e-9));
  REQUIRE(improved.length_px < before);
  REQUIRE(improved.passes >= 1);
}

TEST_CASE("2-opt never returns a worse or invalid tour") {
  const double x[9] = {0.0, 1.5, 4.0, 2.5, 9.0, 7.0, 3.0, 11.0, 6.0};
  vrp::DistanceMatrix dist(9);
  for (vrp::NodeId i = 0; i < 9; ++i) {
    for (vrp::NodeId j = 0; j < 9; ++j) dist.set(i, j, std::fabs(x[i] - x[j]));
  }
  const auto neighbours = vrp::build_neighbour_index(dist);
  const std::vector<vrp::NodeId> stores = {1, 2, 3, 4, 5, 6, 7, 8};

  vrp::KeyedRng rng(vrp::make_key(60, 1, 0, 0, 4));
  for (int trial = 0; trial < 300; ++trial) {
    const std::vector<vrp::NodeId> tour = vrp::nearest_neighbour_tour(stores, trial % 8, neighbours.node);
    const double before = vrp::path_length_px(dist, tour);
    const vrp::TwoOptResult improved = vrp::two_opt_search(tour, before, dist, neighbours, 5);
    REQUIRE(same_store_set(improved.tour, stores));
    REQUIRE(improved.length_px <= before + 1e-12);
    REQUIRE(improved.length_px == Approx(vrp::path_length_px(dist, improved.tour)).margin(1e-9));
  }
}

TEST_CASE("2-opt improves the 711 nearest-neighbour tour") {
  const auto data = vrp::io::resolve_data_dir("");
  const vrp::Instance inst = vrp::io::load_instance_dir(data);
  const vrp::DistanceMatrix dist = vrp::io::load_distance_matrix_csv(data / "distance_matrix.csv");

  std::vector<vrp::NodeId> stores;
  for (int i = 1; i < inst.node_count; ++i) stores.push_back(i);

  const auto neighbours = vrp::build_neighbour_index(dist);
  const std::vector<vrp::NodeId> tour = vrp::nearest_neighbour_tour(stores, 0, neighbours.node);
  const double before = vrp::path_length_px(dist, tour);

  // The archived stage-1 nearest-neighbour seed is in the same range as the published 31592 px tour,
  // which is the sanity band gate V7 uses.
  REQUIRE(before > 30000.0);
  REQUIRE(before < 45000.0);

  const vrp::TwoOptResult improved = vrp::two_opt_search(tour, before, dist, neighbours, 5);
  REQUIRE(same_store_set(improved.tour, stores));
  REQUIRE(improved.length_px < before);
  REQUIRE(improved.length_px > 30000.0);
}

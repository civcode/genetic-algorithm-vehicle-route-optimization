#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <stdexcept>
#include <vector>

#include "vrp/core/types.hpp"
#include "vrp/graph/matrix.hpp"
#include "vrp/vrp/split.hpp"

namespace {

vrp::Instance line_instance(std::vector<double> demands, double capacity) {
  vrp::Instance inst;
  inst.node_count = static_cast<int>(demands.size());
  inst.capacity = capacity;
  inst.demand = demands;
  for (int i = 0; i < inst.node_count; ++i) inst.coords.push_back({0.0, static_cast<double>(i)});
  return inst;
}

// Depot at (0,0), stores on the row at columns 1..n -> distance depot->store k is k.
vrp::DistanceMatrix line_matrix(int nodes) {
  vrp::DistanceMatrix m(static_cast<std::size_t>(nodes));
  for (int i = 0; i < nodes; ++i) {
    for (int j = 0; j < nodes; ++j) m.set(i, j, std::abs(static_cast<double>(i - j)));
  }
  return m;
}

}  // namespace

TEST_CASE("splitting minimises total tour length and respects capacity") {
  // Four stores in a line, demand 4 each, capacity 8 -> exactly two two-store tours.
  const vrp::Instance inst = line_instance({0.0, 4.0, 4.0, 4.0, 4.0}, 8.0);
  const vrp::DistanceMatrix dist = line_matrix(5);
  const vrp::SplitOptions options{8.0, vrp::SplitMode::CapacityOnly, 0.0, 0.0, {}};

  // order 1,2,3,4 -> tours [1,2] and [3,4]
  const vrp::SplitResult forward = vrp::split_cyclic_sequence(inst, dist, {1, 2, 3, 4}, options);
  REQUIRE(forward.routes.size() == 2);
  REQUIRE(forward.routes[0].nodes == std::vector<vrp::NodeId>{0, 3, 4, 0});   // walked backwards
  REQUIRE(forward.routes[1].nodes == std::vector<vrp::NodeId>{0, 1, 2, 0});
  REQUIRE(forward.total_length_px == Catch::Approx(12.0).margin(1e-12));
  REQUIRE(forward.route_lengths_px[0] == Catch::Approx(8.0).margin(1e-12));
  REQUIRE(forward.route_lengths_px[1] == Catch::Approx(4.0).margin(1e-12));
  REQUIRE(forward.routes[0].demand == 8.0);

  // A bad order costs more: the splitter optimises the partition, not the sequence.
  const vrp::SplitResult mixed = vrp::split_cyclic_sequence(inst, dist, {1, 3, 2, 4}, options);
  REQUIRE(mixed.total_length_px > forward.total_length_px);
}

TEST_CASE("a store above capacity makes the legacy splitter report its sentinel") {
  const vrp::Instance inst = line_instance({0.0, 20.0, 3.0}, 5.0);
  const vrp::DistanceMatrix dist = line_matrix(3);
  const vrp::SplitResult result =
      vrp::split_cyclic_sequence(inst, dist, {1, 2}, vrp::SplitOptions{5.0, vrp::SplitMode::CapacityOnly, 0.0, 0.0, {}});
  REQUIRE(result.infeasible);
  REQUIRE(result.total_length_px >= vrp::kLegacyInfeasibleCost * 0.5);
  REQUIRE(result.routes.empty());
}

TEST_CASE("extended mode enforces the tour distance limit, and can become infeasible") {
  // Stores at columns 1..4 in a line, demand 1 each, capacity 2: capacity already forces two-store
  // tours, so D decides whether a tour that reaches store 4 (8 px out-and-back) is possible at all.
  const vrp::Instance inst = line_instance({0.0, 1.0, 1.0, 1.0, 1.0}, 2.0);
  const vrp::DistanceMatrix dist = line_matrix(5);

  vrp::SplitOptions wide{2.0, vrp::SplitMode::Extended, 1e9, 1e9, {0.001, 0.01}};
  const vrp::SplitResult split = vrp::split_cyclic_sequence(inst, dist, {1, 2, 3, 4}, wide);
  REQUIRE(split.routes.size() == 2);
  REQUIRE(split.total_length_px == Catch::Approx(12.0).margin(1e-12));

  vrp::SplitOptions just_enough{2.0, vrp::SplitMode::Extended, 8.0, 1e9, {0.001, 0.01}};
  const vrp::SplitResult still_feasible = vrp::split_cyclic_sequence(inst, dist, {1, 2, 3, 4}, just_enough);
  REQUIRE(still_feasible.routes.size() == 2);

  // Below the cheapest tour that can reach store 4 the archived splitter cannot cover that store and
  // reports its 1e100 sentinel instead of a partial solution. That is why the archived drivers set D
  // and T high enough to exclude them from the optimisation.
  vrp::SplitOptions too_tight{2.0, vrp::SplitMode::Extended, 7.9, 1e9, {0.001, 0.01}};
  const vrp::SplitResult infeasible = vrp::split_cyclic_sequence(inst, dist, {1, 2, 3, 4}, too_tight);
  REQUIRE(infeasible.infeasible);
  REQUIRE(infeasible.routes.empty());
}

TEST_CASE("extended mode time limit is distance only; the documented k2 term is not in the constraint") {
  // Depot with four stores at unit distance in the four compass directions.
  vrp::Instance inst;
  inst.node_count = 5;
  inst.capacity = 100.0;
  inst.coords = {{0.0, 0.0}, {0.0, 1.0}, {1.0, 0.0}, {0.0, -1.0}, {-1.0, 0.0}};
  inst.demand = {0.0, 1.0, 1.0, 1.0, 1.0};
  vrp::DistanceMatrix dist(5);
  for (int i = 0; i < 5; ++i) {
    for (int j = 0; j < 5; ++j) {
      const double dr = inst.coords[static_cast<std::size_t>(i)].row_px - inst.coords[static_cast<std::size_t>(j)].row_px;
      const double dc = inst.coords[static_cast<std::size_t>(i)].col_px - inst.coords[static_cast<std::size_t>(j)].col_px;
      dist.set(i, j, std::sqrt(dr * dr + dc * dc));
    }
  }

  vrp::SplitOptions open{100.0, vrp::SplitMode::Extended, 1e9, 1e9, {0.001, 0.01}};
  const vrp::SplitResult whole = vrp::split_cyclic_sequence(inst, dist, {1, 2, 3, 4}, open);
  REQUIRE(whole.routes.size() == 1);
  REQUIRE(whole.total_length_px == Catch::Approx(2.0 + 3.0 * std::sqrt(2.0)).margin(1e-12));   // 6.2426

  // T = 0.005 h is below 6.2426 * k1, so the four-store tour is rejected, while each two-store tour
  // costs 3.414 px -> 0.00341 h and stays admissible. The documented per-stop term would give
  // 3.414 * 0.001 + 2 * 0.01 = 0.0234 h and reject it: the archived test is `cost * k1 < T` only.
  vrp::SplitOptions tight{100.0, vrp::SplitMode::Extended, 1e9, 0.005, {0.001, 0.01}};
  const vrp::SplitResult split = vrp::split_cyclic_sequence(inst, dist, {1, 2, 3, 4}, tight);
  REQUIRE(split.routes.size() == 2);
  REQUIRE(split.total_length_px == Catch::Approx(2.0 * (2.0 + std::sqrt(2.0))).margin(1e-12));
  // The partition the DP reaches is {1} and {2,3,4}; alternative splits tie on cost and the legacy
  // strict `<` keeps the first one found.
  REQUIRE(split.routes[0].nodes.size() == 5);   // depot, 3 stores, depot
  REQUIRE(split.routes[1].nodes.size() == 3);   // depot, 1 store, depot
}

TEST_CASE("splitting rejects malformed input") {
  const vrp::Instance inst = line_instance({0.0, 4.0, 4.0}, 8.0);
  const vrp::DistanceMatrix dist = line_matrix(3);
  REQUIRE_THROWS_AS(vrp::split_cyclic_sequence(inst, dist, {}, vrp::SplitOptions{8.0, vrp::SplitMode::CapacityOnly, 0.0, 0.0, {}}),
                    std::invalid_argument);
  REQUIRE_THROWS_AS(vrp::split_cyclic_sequence(inst, dist, {1, 2}, vrp::SplitOptions{0.0, vrp::SplitMode::CapacityOnly, 0.0, 0.0, {}}),
                    std::invalid_argument);
  REQUIRE_THROWS_AS(vrp::split_cyclic_sequence(inst, dist, {1, 1}, vrp::SplitOptions{8.0, vrp::SplitMode::CapacityOnly, 0.0, 0.0, {}}),
                    std::invalid_argument);
  REQUIRE_THROWS_AS(vrp::split_cyclic_sequence(inst, dist, {0, 1}, vrp::SplitOptions{8.0, vrp::SplitMode::CapacityOnly, 0.0, 0.0, {}}),
                    std::invalid_argument);
}

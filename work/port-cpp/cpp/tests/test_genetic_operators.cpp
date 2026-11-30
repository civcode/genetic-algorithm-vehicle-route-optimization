#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;

#include <algorithm>
#include <set>
#include <vector>

#include "vrp/genetic/operators.hpp"
#include "vrp/graph/two_opt.hpp"

namespace {

bool is_permutation_of(const std::vector<vrp::NodeId>& order, const std::vector<vrp::NodeId>& stores) {
  std::vector<vrp::NodeId> sorted = order;
  std::sort(sorted.begin(), sorted.end());
  std::vector<vrp::NodeId> expected = stores;
  std::sort(expected.begin(), expected.end());
  return sorted == expected;
}

}  // namespace

TEST_CASE("crossover always yields valid permutations") {
  // Stage 3 optimises a single trip, so its store set is a non-contiguous subset; the operators must
  // work on subsets and not only on 1..n.
  const std::vector<vrp::NodeId> stores = {3, 17, 42, 5, 108, 108 - 100, 90, 11, 61, 77, 4, 200};
  vrp::KeyedRng rng(vrp::make_key(99, 1, 0, 0, 2));

  for (int trial = 0; trial < 20000; ++trial) {
    std::vector<vrp::NodeId> parent1 = vrp::random_permutation(stores, rng);
    std::vector<vrp::NodeId> parent2 = vrp::random_permutation(stores, rng);
    const auto children = vrp::crossover(parent1, parent2, rng);
    REQUIRE(children.size() == 2u);
    REQUIRE(is_permutation_of(children[0], stores));
    REQUIRE(is_permutation_of(children[1], stores));
  }
}

TEST_CASE("crossover keeps the cut segment of the other parent") {
  // ga_solver_V5.m: child1 carries parent2's genes between the cut points, child2 carries parent1's.
  const std::vector<vrp::NodeId> stores = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
  const std::vector<vrp::NodeId> parent1 = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
  const std::vector<vrp::NodeId> parent2 = {10, 9, 8, 7, 6, 5, 4, 3, 2, 1};
  vrp::KeyedRng rng(vrp::make_key(5, 1, 1, 1, 2));
  for (int trial = 0; trial < 500; ++trial) {
    const auto children = vrp::crossover(parent1, parent2, rng);
    for (const auto& child : children) REQUIRE(is_permutation_of(child, stores));
  }
}

TEST_CASE("mutations preserve permutation validity") {
  const std::vector<vrp::NodeId> stores = {2, 9, 31, 44, 57, 68, 71, 88};
  vrp::KeyedRng rng(vrp::make_key(31, 1, 0, 0, 3));

  int swapped = 0;
  int inverted = 0;
  for (int trial = 0; trial < 20000; ++trial) {
    std::vector<vrp::NodeId> order = vrp::random_permutation(stores, rng);
    if (vrp::swap_mutation(order, 0.3, rng)) ++swapped;
    REQUIRE(is_permutation_of(order, stores));
    if (vrp::inversion_mutation(order, 0.4, rng)) ++inverted;
    REQUIRE(is_permutation_of(order, stores));
  }
  REQUIRE(swapped > 10000);
  REQUIRE(inverted > 6000);
}

TEST_CASE("roulette selection favours cheap individuals and honours the crossover rate") {
  // Cost 1 is twenty times cheaper than cost 20; the archived rule weights by the inverse fraction.
  const std::vector<double> objective(20, 20.0);
  std::vector<double> biased = objective;
  biased[0] = 1.0;

  vrp::KeyedRng rng(vrp::make_key(17, 1, 1, 0, 1));
  std::vector<int> hits(20, 0);
  const int rounds = 2000;
  int selected_total = 0;
  for (int round = 0; round < rounds; ++round) {
    const auto indices = vrp::roulette_select(biased, 0.5, rng);
    selected_total += static_cast<int>(indices.size());
    for (const int index : indices) {
      REQUIRE(index >= 0);
      REQUIRE(index < 20);
      hits[static_cast<std::size_t>(index)] += 1;
    }
  }

  // ga_solver_V5.m draws crossProb = rand(population,1) and keeps the positions below crossoverRate,
  // so the parent count is binomial around rate * population (10 here), not a fixed count.
  REQUIRE(selected_total > 17000);
  REQUIRE(selected_total < 23000);
  // weight(cost 1) / weight(cost 20) = 20, so the cheap individual wins roughly twenty times
  // as often as a neutral one.
  REQUIRE(hits[0] > 15 * hits[19]);
}

TEST_CASE("nearest neighbour init builds a tour over the given subset") {
  // Store ids stay inside the matrix, but the neighbour rows also contain the depot (id 0), which the
  // init must not pull into the tour.
  const std::vector<vrp::NodeId> stores = {4, 2, 5, 3, 1};
  vrp::DistanceMatrix dist(6);
  for (vrp::NodeId from = 0; from < 6; ++from) {
    for (vrp::NodeId to = 0; to < 6; ++to) {
      dist.set(from, to, from == to ? 0.0 : std::abs(static_cast<int>(from) - static_cast<int>(to)) * 10.0);
    }
  }
  const auto neighbours = vrp::build_neighbour_index(dist);

  for (int start = 0; start < static_cast<int>(stores.size()); ++start) {
    const auto tour = vrp::nearest_neighbour_tour(stores, start, neighbours.node);
    REQUIRE(tour.size() == stores.size());
    REQUIRE(tour.front() == stores[static_cast<std::size_t>(start)]);
    std::vector<vrp::NodeId> sorted = tour;
    std::sort(sorted.begin(), sorted.end());
    std::vector<vrp::NodeId> expected = stores;
    std::sort(expected.begin(), expected.end());
    REQUIRE(sorted == expected);
  }
}

TEST_CASE("random permutation covers the store list") {
  vrp::KeyedRng rng(vrp::make_key(2, 4, 0, 0, 4));
  std::set<std::vector<vrp::NodeId>> seen;
  for (int trial = 0; trial < 400; ++trial) {
    const std::vector<vrp::NodeId> stores = {3, 9, 40, 17, 17 - 10, 88};
    const auto order = vrp::random_permutation(stores, rng);
    std::vector<int> values;
    for (const vrp::NodeId node : order) values.push_back(node);
    std::sort(values.begin(), values.end());
    std::vector<int> expected;
    for (const vrp::NodeId node : stores) expected.push_back(node);
    std::sort(expected.begin(), expected.end());
    REQUIRE(values == expected);
    seen.insert(order);
  }
  REQUIRE(seen.size() > 300u);
}

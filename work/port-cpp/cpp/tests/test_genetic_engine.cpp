#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;

#include <algorithm>
#include <cmath>
#include <vector>

#include "vrp/genetic/engine.hpp"
#include "vrp/graph/matrix.hpp"
#include "vrp/graph/tour.hpp"

namespace {

// Small symmetric instance: depot 0 plus stores 1..6 on a line with a detour, so tour costs differ.
vrp::DistanceMatrix sample_matrix() {
  const double x[7] = {0.0, 1.0, 2.0, 6.0, 3.5, 8.0, 5.0};
  vrp::DistanceMatrix dist(7);
  for (vrp::NodeId i = 0; i < 7; ++i) {
    for (vrp::NodeId j = 0; j < 7; ++j) dist.set(i, j, std::fabs(x[i] - x[j]));
  }
  return dist;
}

vrp::GaConfig sample_config() {
  vrp::GaConfig config;
  config.population_size = 12;
  config.generations = 40;
  config.crossover_rate = 0.5;
  config.swap_mutation_rate = 0.01;
  config.inversion_mutation_rate = 0.1;
  config.ticket_rate = 0.2;
  config.enable_two_opt = false;
  config.init_mode = "RandomPermutation";
  return config;
}

}  // namespace

TEST_CASE("the same seed reproduces the same run bit for bit") {
  const vrp::DistanceMatrix dist = sample_matrix();
  const std::vector<vrp::NodeId> stores = {1, 2, 3, 4, 5, 6};
  const vrp::GaConfig config = sample_config();
  const vrp::OrderCost cost = [&](const std::vector<vrp::NodeId>& order) { return vrp::path_length_px(dist, order); };
  const vrp::LocalImprove none = [](const std::vector<vrp::NodeId>& order, double) { return order; };

  const vrp::GaResult a = vrp::run_ga(stores, config, cost, none, 20090614, vrp::ExecutionPolicy::Sequential);
  const vrp::GaResult b = vrp::run_ga(stores, config, cost, none, 20090614, vrp::ExecutionPolicy::Sequential);

  REQUIRE(a.best_order == b.best_order);
  REQUIRE(a.best_cost_px == Approx(b.best_cost_px).margin(0.0));
  REQUIRE(a.final_costs == b.final_costs);
  REQUIRE(a.history.size() == b.history.size());
  REQUIRE(a.evaluations == b.evaluations);

  // A different seed is a different run.
  const vrp::GaResult c = vrp::run_ga(stores, config, cost, none, 20090615, vrp::ExecutionPolicy::Sequential);
  REQUIRE(c.final_costs != b.final_costs);
}

TEST_CASE("elitism keeps the recorded best from getting worse") {
  // ga_solver_V5.m carries bufChrom into every generation, so min(objVal) is non-increasing. A port
  // without that step decays (observed during M5: the population mean exploded), which is why this is
  // asserted rather than merely hoped for.
  const vrp::DistanceMatrix dist = sample_matrix();
  const std::vector<vrp::NodeId> stores = {1, 2, 3, 4, 5, 6};
  vrp::GaConfig config = sample_config();
  config.generations = 120;
  const vrp::OrderCost cost = [&](const std::vector<vrp::NodeId>& order) { return vrp::path_length_px(dist, order); };
  const vrp::LocalImprove none = [](const std::vector<vrp::NodeId>& order, double) { return order; };

  const vrp::GaResult result = vrp::run_ga(stores, config, cost, none, 7, vrp::ExecutionPolicy::Sequential);
  REQUIRE(result.history.size() == static_cast<std::size_t>(config.generations));
  for (std::size_t i = 1; i < result.history.size(); ++i) {
    REQUIRE(result.history[i].best_px <= result.history[i - 1].best_px + 1e-12);
  }
  REQUIRE(result.history.back().best_px <= result.history.front().best_px + 1e-12);
}

TEST_CASE("the engine keeps population size and permutation validity through double buffering") {
  const vrp::DistanceMatrix dist = sample_matrix();
  // Non-contiguous store ids inside the sample matrix, like a stage-3 trip subset.
  const std::vector<vrp::NodeId> stores = {2, 4, 6, 1, 5, 3};
  const vrp::GaConfig config = sample_config();
  const vrp::OrderCost cost = [&](const std::vector<vrp::NodeId>& order) { return vrp::path_length_px(dist, order); };
  const vrp::LocalImprove none = [](const std::vector<vrp::NodeId>& order, double) { return order; };

  const vrp::GaResult result = vrp::run_ga(stores, config, cost, none, 991, vrp::ExecutionPolicy::Sequential);
  REQUIRE(result.final_population.count() == config.population_size);
  REQUIRE(static_cast<int>(result.final_costs.size()) == config.population_size);
  REQUIRE(result.final_population.genes() == static_cast<int>(stores.size()));

  std::vector<vrp::NodeId> expected = stores;
  std::sort(expected.begin(), expected.end());
  for (int i = 0; i < result.final_population.count(); ++i) {
    std::vector<vrp::NodeId> row = result.final_population.order(i);
    REQUIRE(row.size() == stores.size());
    std::sort(row.begin(), row.end());
    REQUIRE(row == expected);
  }

  // Every individual that entered the final population was evaluated (the engine evaluates each row).
  REQUIRE(result.evaluations >= static_cast<long long>(config.population_size));
}

TEST_CASE("a seeded population is used as generation one") {
  const vrp::DistanceMatrix dist = sample_matrix();
  const std::vector<vrp::NodeId> stores = {1, 2, 3, 4, 5, 6};
  vrp::GaConfig config = sample_config();
  config.generations = 1;
  config.crossover_rate = 0.0;     // no crossover
  config.swap_mutation_rate = 0.0;
  config.inversion_mutation_rate = 0.0;

  vrp::Population seeded(config.population_size, static_cast<int>(stores.size()));
  std::vector<vrp::NodeId> good = {1, 2, 3, 5, 4, 6};
  for (int i = 0; i < config.population_size; ++i) seeded.set_order(i, good);

  const vrp::OrderCost cost = [&](const std::vector<vrp::NodeId>& order) { return vrp::path_length_px(dist, order); };
  const vrp::LocalImprove none = [](const std::vector<vrp::NodeId>& order, double) { return order; };

  const vrp::GaResult result = vrp::run_ga(stores, config, cost, none, 3, vrp::ExecutionPolicy::Sequential, &seeded);
  REQUIRE(result.best_order == good);
  REQUIRE(result.history.front().best_px == Approx(result.history.front().worst_px).margin(0.0));
  REQUIRE(result.history.front().best_px == Approx(vrp::path_length_px(dist, good)).margin(1e-9));
}

TEST_CASE("an adaptive schedule is opt-in and changes rates only when asked") {
  const vrp::DistanceMatrix dist = sample_matrix();
  const std::vector<vrp::NodeId> stores = {1, 2, 3, 4, 5, 6};
  const vrp::OrderCost cost = [&](const std::vector<vrp::NodeId>& order) { return vrp::path_length_px(dist, order); };
  const vrp::LocalImprove none = [](const std::vector<vrp::NodeId>& order, double) { return order; };

  vrp::GaConfig off = sample_config();
  off.generations = 30;
  off.adaptive_mutation = false;
  const vrp::GaResult static_run = vrp::run_ga(stores, off, cost, none, 5, vrp::ExecutionPolicy::Sequential);
  for (const auto& record : static_run.history) {
    REQUIRE(record.swap_rate == Approx(off.swap_mutation_rate).margin(1e-12));
    REQUIRE(record.inversion_rate == Approx(off.inversion_mutation_rate).margin(1e-12));
  }

  vrp::GaConfig on = sample_config();
  on.generations = 30;
  on.adaptive_mutation = true;
  on.period_alt = 5;
  on.swap_mutation_delta = 0.0005;
  on.ticket_rate_high = 0.5;
  const vrp::GaResult adaptive_run = vrp::run_ga(stores, on, cost, none, 5, vrp::ExecutionPolicy::Sequential);

  bool changed = false;
  for (const auto& record : adaptive_run.history) {
    if (std::fabs(record.swap_rate - on.swap_mutation_rate) > 1e-12) changed = true;
  }
  REQUIRE(changed);
  // The caller's configuration object is not mutated by the run.
  REQUIRE(off.swap_mutation_rate == Approx(0.01).margin(1e-12));
  REQUIRE(on.swap_mutation_rate == Approx(0.01).margin(1e-12));
}

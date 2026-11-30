#include <catch2/catch_all.hpp>
#include <catch2/catch_approx.hpp>

#include <vector>

#include "vrp/genetic/engine.hpp"
#include "vrp/graph/tour.hpp"
#include "vrp/parallel/execution.hpp"

namespace {

// Seven collinear points, so a tour length is an exact small integer and comparisons can demand
// margin(0.0). The point of this file is bit-for-bit agreement, not quality.
vrp::DistanceMatrix sample_matrix() {
  const double x[7] = {0.0, 1.0, 2.0, 6.0, 3.5, 8.0, 5.0};
  vrp::DistanceMatrix dist(7);
  for (vrp::NodeId i = 0; i < 7; ++i) {
    for (vrp::NodeId j = 0; j < 7; ++j) dist.set(i, j, std::fabs(x[i] - x[j]));
  }
  return dist;
}

vrp::GaConfig sample_config(const int generations, const bool two_opt) {
  vrp::GaConfig config;
  config.population_size = 12;
  config.generations = generations;
  config.crossover_rate = 0.5;
  config.swap_mutation_rate = 0.01;
  config.inversion_mutation_rate = 0.1;
  config.ticket_rate = 0.2;
  config.enable_two_opt = two_opt;
  config.two_opt_period = 4;
  config.neighbours_to_check = 3;
  config.init_mode = "RandomPermutation";
  return config;
}

}  // namespace

TEST_CASE("the parallel seam covers the index range exactly once") {
  std::vector<int> hits(50, 0);
  vrp::parallel_for(0, hits.size(), vrp::ExecutionPolicy::Sequential, [&](std::size_t i) { ++hits[i]; });
  hits.assign(50, 0);
  vrp::parallel_for(0, hits.size(), vrp::ExecutionPolicy::Tbb, [&](std::size_t i) { ++hits[i]; });
  for (const int hit : hits) REQUIRE(hit == 1);

  REQUIRE(vrp::reduce_sum(std::vector<double>{1.5, -2.25, 4.0, 0.125}, vrp::ExecutionPolicy::Sequential) ==
          vrp::reduce_sum(std::vector<double>{1.5, -2.25, 4.0, 0.125}, vrp::ExecutionPolicy::Tbb));
}

TEST_CASE("set_thread_budget is what backend_info reports") {
  if (!vrp::tbb_backend_available()) SKIP("built without oneTBB");

  vrp::set_thread_budget(3);
  const vrp::BackendInfo capped = vrp::backend_info(vrp::ExecutionPolicy::Tbb);
  REQUIRE(capped.name == "tbb");
  REQUIRE(capped.threads == 3);
  REQUIRE(capped.hardware >= 1);

  vrp::set_thread_budget(1);
  REQUIRE(vrp::backend_info(vrp::ExecutionPolicy::Tbb).threads == 1);

  // Lifting the cap returns to the hardware-sized budget, and the sequential backend never reports a cap.
  vrp::set_thread_budget(0);
  REQUIRE(vrp::backend_info(vrp::ExecutionPolicy::Sequential).name == "sequential");
  REQUIRE(vrp::backend_info(vrp::ExecutionPolicy::Tbb).threads >= 1);
}

TEST_CASE("gate V8: a GA run is bit-identical across backends and thread budgets") {
  if (!vrp::tbb_backend_available()) SKIP("built without oneTBB");

  const vrp::DistanceMatrix dist = sample_matrix();
  const std::vector<vrp::NodeId> stores = {1, 2, 3, 4, 5, 6};
  const vrp::GaConfig config = sample_config(60, false);
  const vrp::OrderCost cost = [&](const std::vector<vrp::NodeId>& order) { return vrp::path_length_px(dist, order); };
  const vrp::LocalImprove none = [](const std::vector<vrp::NodeId>& order, double) { return order; };

  const vrp::GaResult reference =
      vrp::run_ga(stores, config, cost, none, 20090614, vrp::ExecutionPolicy::Sequential);
  REQUIRE(reference.evaluations > 0);

  // Fitness evaluation is keyed by pair or individual index, so the number of evaluations and the order in
  // which they happen cannot depend on how many threads served them.
  for (const std::size_t threads : {1u, 2u, 4u, 8u}) {
    vrp::set_thread_budget(threads);
    const vrp::GaResult parallel = vrp::run_ga(stores, config, cost, none, 20090614, vrp::ExecutionPolicy::Tbb);
    INFO("threads " << threads);
    REQUIRE(parallel.best_order == reference.best_order);
    REQUIRE(parallel.best_cost_px == Catch::Approx(reference.best_cost_px).margin(0.0));
    REQUIRE(parallel.evaluations == reference.evaluations);
    REQUIRE(parallel.history.size() == reference.history.size());
    REQUIRE(parallel.final_costs.size() == reference.final_costs.size());
    for (std::size_t i = 0; i < parallel.final_costs.size(); ++i) {
      REQUIRE(parallel.final_costs[i] == Catch::Approx(reference.final_costs[i]).margin(0.0));
    }
  }
  vrp::set_thread_budget(0);
}

TEST_CASE("gate V8: the periodic local-search phase is deterministic under the parallel backend too") {
  if (!vrp::tbb_backend_available()) SKIP("built without oneTBB");

  const vrp::DistanceMatrix dist = sample_matrix();
  const std::vector<vrp::NodeId> stores = {2, 4, 6, 1, 5, 3};   // non-contiguous, like a stage-3 subset
  const vrp::GaConfig config = sample_config(40, true);
  const vrp::OrderCost cost = [&](const std::vector<vrp::NodeId>& order) { return vrp::path_length_px(dist, order); };
  const vrp::LocalImprove none = [](const std::vector<vrp::NodeId>& order, double) { return order; };

  const vrp::GaResult reference =
      vrp::run_ga(stores, config, cost, none, 4242, vrp::ExecutionPolicy::Sequential);
  for (const std::size_t threads : {1u, 4u}) {
    vrp::set_thread_budget(threads);
    const vrp::GaResult parallel = vrp::run_ga(stores, config, cost, none, 4242, vrp::ExecutionPolicy::Tbb);
    INFO("threads " << threads);
    REQUIRE(parallel.best_order == reference.best_order);
    REQUIRE(parallel.best_cost_px == Catch::Approx(reference.best_cost_px).margin(0.0));
    REQUIRE(parallel.evaluations == reference.evaluations);
  }
  vrp::set_thread_budget(0);
}

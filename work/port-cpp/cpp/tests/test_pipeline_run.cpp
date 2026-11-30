#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;

#include <algorithm>
#include <filesystem>
#include <set>
#include <vector>

#include "vrp/core/instance.hpp"
#include "vrp/io/config.hpp"
#include "vrp/io/csv.hpp"
#include "vrp/pipeline/pipeline.hpp"

#ifndef VRP_TEST_CONFIG_DIR
#define VRP_TEST_CONFIG_DIR "."
#endif

namespace {

struct Scenario {
  vrp::Instance instance;
  vrp::DistanceMatrix dist;
  vrp::PipelineConfig config;
};

Scenario smoke_scenario() {
  const auto data = vrp::io::resolve_data_dir("");
  Scenario scenario;
  scenario.instance = vrp::io::load_instance_by_name("711").instance;
  scenario.dist = vrp::io::load_distance_matrix_csv(data / "distance_matrix.csv");
  scenario.config = vrp::io::load_run_config(std::filesystem::path(VRP_TEST_CONFIG_DIR) / "smoke.json");
  scenario.config.seed = 20090614;
  return scenario;
}

void require_valid_solution(const vrp::PipelineResult& result, const vrp::Instance& inst) {
  const int stores = inst.node_count - 1;
  std::vector<int> visits(static_cast<std::size_t>(inst.node_count), 0);
  double demand_total = 0.0;

  for (const auto& route : result.routes) {
    REQUIRE(route.nodes.size() >= 3u);                       // depot, at least one store, depot
    REQUIRE(route.nodes.front() == vrp::kDepotId);
    REQUIRE(route.nodes.back() == vrp::kDepotId);
    REQUIRE(route.demand <= inst.capacity + 1e-9);
    REQUIRE(route.length_px > 0.0);
    demand_total += route.demand;

    for (std::size_t i = 1; i + 1 < route.nodes.size(); ++i) {
      const vrp::NodeId store = route.nodes[i];
      REQUIRE(store > 0);
      REQUIRE(store < inst.node_count);
      visits[static_cast<std::size_t>(store)] += 1;
    }
  }

  // every store served exactly once
  int served = 0;
  for (int i = 1; i < inst.node_count; ++i) {
    REQUIRE(visits[static_cast<std::size_t>(i)] == 1);
    ++served;
  }
  REQUIRE(served == stores);

  // total demand served equals the instance demand, and capacity forces the truck count
  REQUIRE(demand_total == Approx(vrp::total_demand(inst)).margin(1e-9));
  const int minimum_trips = static_cast<int>((vrp::total_demand(inst) + inst.capacity - 1) / inst.capacity);
  REQUIRE(static_cast<int>(result.routes.size()) >= minimum_trips);

  // cost bookkeeping
  double sum = 0.0;
  for (const double length : result.route_lengths_px) sum += length;
  REQUIRE(sum == Approx(result.total_cost_px).margin(1e-6));
  REQUIRE(result.total_cost_px > 0.0);
  REQUIRE(result.tsp_cost_px > 0.0);
}

}  // namespace

TEST_CASE("the three-stage pipeline runs end to end on the 711 instance") {
  const Scenario scenario = smoke_scenario();
  const vrp::PipelineResult result =
      vrp::run_pipeline(scenario.instance, scenario.dist, scenario.config, vrp::ExecutionPolicy::Sequential);

  require_valid_solution(result, scenario.instance);

  REQUIRE(result.stages.size() == 3u);
  REQUIRE(result.stages[0].name == "tsp");
  REQUIRE(result.stages[1].name == "vrp");
  REQUIRE(result.stages[2].name == "trips");
  REQUIRE(result.evaluations > 0);

  // Convergence history is recorded per stage, subsampled by the configured stride. Stage 3 runs one
  // GA per trip, so it is recorded as a single aggregate record instead of a per-generation series.
  for (const auto& stage : result.stages) REQUIRE_FALSE(stage.history.empty());
  REQUIRE(result.stages[0].history.front().generation == 1);
  REQUIRE(result.stages[1].history.front().generation == 1);
  REQUIRE(result.stages[2].history.size() == 1u);
  REQUIRE(result.stages[2].history.front().generation == scenario.config.trips.generations);
  REQUIRE(result.stages[2].history.front().best_px == Approx(result.total_cost_px).margin(1e-6));

  // The nearest-neighbour seed is already in the range of the published 31592 px tour.
  REQUIRE(result.tsp_cost_px > 30000.0);
  REQUIRE(result.tsp_cost_px < 60000.0);

  // Stage 3 only accepts improvements, so the final solution cannot be worse than the stage-2 split.
  REQUIRE(result.total_cost_px <= result.split_before_trip_opt.total_length_px + 1e-9);
  REQUIRE(result.split_before_trip_opt.routes.size() == result.routes.size());
}

TEST_CASE("a pipeline run is reproducible and seed-sensitive") {
  const Scenario scenario = smoke_scenario();

  const vrp::PipelineResult a =
      vrp::run_pipeline(scenario.instance, scenario.dist, scenario.config, vrp::ExecutionPolicy::Sequential);
  const vrp::PipelineResult b =
      vrp::run_pipeline(scenario.instance, scenario.dist, scenario.config, vrp::ExecutionPolicy::Sequential);

  REQUIRE(a.tsp_order == b.tsp_order);
  REQUIRE(a.tsp_cost_px == Approx(b.tsp_cost_px).margin(0.0));
  REQUIRE(a.total_cost_px == Approx(b.total_cost_px).margin(0.0));
  REQUIRE(a.routes.size() == b.routes.size());
  for (std::size_t i = 0; i < a.routes.size(); ++i) {
    REQUIRE(a.routes[i].nodes == b.routes[i].nodes);
    REQUIRE(a.routes[i].demand == Approx(b.routes[i].demand).margin(0.0));
  }
  REQUIRE(a.stages[1].history.size() == b.stages[1].history.size());
  for (std::size_t i = 0; i < a.stages[1].history.size(); ++i) {
    REQUIRE(a.stages[1].history[i].best_px == Approx(b.stages[1].history[i].best_px).margin(0.0));
    REQUIRE(a.stages[1].history[i].mean_px == Approx(b.stages[1].history[i].mean_px).margin(0.0));
    REQUIRE(a.stages[1].history[i].worst_px == Approx(b.stages[1].history[i].worst_px).margin(0.0));
  }

  vrp::PipelineConfig other = scenario.config;
  other.seed = scenario.config.seed + 1;
  const vrp::PipelineResult c =
      vrp::run_pipeline(scenario.instance, scenario.dist, other, vrp::ExecutionPolicy::Sequential);
  require_valid_solution(c, scenario.instance);
  REQUIRE(c.tsp_order != a.tsp_order);
}

TEST_CASE("partial pipelines stop where asked") {
  const Scenario scenario = smoke_scenario();

  const vrp::PipelineResult tsp_only =
      vrp::run_pipeline(scenario.instance, scenario.dist, scenario.config, vrp::ExecutionPolicy::Sequential, 1);
  REQUIRE(tsp_only.stages.size() == 1u);
  REQUIRE(tsp_only.routes.empty());
  REQUIRE(tsp_only.tsp_order.size() == static_cast<std::size_t>(scenario.instance.node_count - 1));

  const vrp::PipelineResult vrp_only =
      vrp::run_pipeline(scenario.instance, scenario.dist, scenario.config, vrp::ExecutionPolicy::Sequential, 2);
  REQUIRE(vrp_only.stages.size() == 2u);
  require_valid_solution(vrp_only, scenario.instance);
  REQUIRE(vrp_only.total_cost_px == Approx(vrp_only.split_before_trip_opt.total_length_px).margin(1e-9));

  REQUIRE_THROWS_AS(vrp::run_pipeline(scenario.instance, scenario.dist, scenario.config,
                                      vrp::ExecutionPolicy::Sequential, 4),
                    std::invalid_argument);
}

TEST_CASE("disabling stage 3 keeps the stage-2 split") {
  Scenario scenario = smoke_scenario();
  scenario.config.trips.generations = 0;

  const vrp::PipelineResult result =
      vrp::run_pipeline(scenario.instance, scenario.dist, scenario.config, vrp::ExecutionPolicy::Sequential);
  require_valid_solution(result, scenario.instance);
  REQUIRE(result.total_cost_px == Approx(result.split_before_trip_opt.total_length_px).margin(1e-9));
  REQUIRE(result.stages.size() == 3u);
  REQUIRE(result.stages[2].generations == 0);
}

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "test_data_dir.hpp"
#include "vrp/io/csv.hpp"
#include "vrp/parallel/execution.hpp"
#include "vrp/pipeline/pipeline.hpp"
#include "vrp/pipeline/sweep.hpp"

namespace {

// A short budget on the real 7-Eleven data: enough work to be a meaningful determinism check, cheap enough
// to run in the test suite.
vrp::PipelineConfig short_config() {
  vrp::PipelineConfig config;
  config.name = "sweep-test";
  config.instance = "711";
  config.seed = 100;
  config.history_stride = 10;
  for (vrp::GaConfig* stage : {&config.tsp, &config.vrp, &config.trips}) {
    stage->population_size = 8;
    stage->generations = 30;
    stage->two_opt_period = 10;
    stage->neighbours_to_check = 5;
  }
  return config;
}

void require_same(const vrp::PipelineResult& a, const vrp::PipelineResult& b) {
  REQUIRE(a.tsp_cost_px == Catch::Approx(b.tsp_cost_px).margin(0.0));
  REQUIRE(a.total_cost_px == Catch::Approx(b.total_cost_px).margin(0.0));
  REQUIRE(a.routes.size() == b.routes.size());
  for (std::size_t i = 0; i < a.routes.size(); ++i) {
    REQUIRE(a.routes[i].nodes == b.routes[i].nodes);
    REQUIRE(a.routes[i].demand == Catch::Approx(b.routes[i].demand).margin(0.0));
  }
  REQUIRE(a.route_lengths_px.size() == b.route_lengths_px.size());
  for (std::size_t i = 0; i < a.route_lengths_px.size(); ++i) {
    REQUIRE(a.route_lengths_px[i] == Catch::Approx(b.route_lengths_px[i]).margin(0.0));
  }
  REQUIRE(a.evaluations == b.evaluations);
  REQUIRE(a.stages.size() == b.stages.size());
  for (std::size_t i = 0; i < a.stages.size(); ++i) {
    REQUIRE(a.stages[i].best_px == Catch::Approx(b.stages[i].best_px).margin(0.0));
    REQUIRE(a.stages[i].evaluations == b.stages[i].evaluations);
  }
}

}  // namespace

TEST_CASE("a swept seed reproduces the same seed run on its own", "[sweep]") {
  const auto dir = vrp_test::data_dir();
  const vrp::Instance inst = vrp::io::load_instance_dir(dir);
  const vrp::DistanceMatrix dist = vrp::io::load_distance_matrix_csv(dir / "distance_matrix.csv");

  vrp::SweepRequest request;
  request.base = short_config();
  request.seed_base = 100;
  request.seeds = 3;
  request.parallel_seeds = 4;
  const std::vector<vrp::SweepRun> swept = vrp::run_sweep(inst, dist, request);

  REQUIRE(swept.size() == 3);
  REQUIRE(swept[0].seed == 100);
  REQUIRE(swept[2].seed == 102);

  for (const vrp::SweepRun& run : swept) {
    vrp::PipelineConfig config = short_config();
    config.seed = run.seed;
    const vrp::PipelineResult standalone = vrp::run_pipeline(inst, dist, config, vrp::ExecutionPolicy::Sequential, 3);
    INFO("seed " << run.seed);
    require_same(run.result, standalone);
  }
}

TEST_CASE("seed execution order does not change any result", "[sweep]") {
  const auto dir = vrp_test::data_dir();
  const vrp::Instance inst = vrp::io::load_instance_dir(dir);
  const vrp::DistanceMatrix dist = vrp::io::load_distance_matrix_csv(dir / "distance_matrix.csv");

  vrp::SweepRequest parallel;
  parallel.base = short_config();
  parallel.seed_base = 7;
  parallel.seeds = 4;
  parallel.parallel_seeds = 4;

  vrp::SweepRequest serial = parallel;
  serial.parallel_seeds = 0;

  const std::vector<vrp::SweepRun> a = vrp::run_sweep(inst, dist, parallel);
  const std::vector<vrp::SweepRun> b = vrp::run_sweep(inst, dist, serial);
  for (std::size_t i = 0; i < a.size(); ++i) {
    INFO("seed " << a[i].seed);
    require_same(a[i].result, b[i].result);
  }
}

TEST_CASE("sweep summary and description report every seed", "[sweep]") {
  const auto dir = vrp_test::data_dir();
  const vrp::Instance inst = vrp::io::load_instance_dir(dir);
  const vrp::DistanceMatrix dist = vrp::io::load_distance_matrix_csv(dir / "distance_matrix.csv");

  vrp::SweepRequest request;
  request.base = short_config();
  request.seed_base = 1;
  request.seeds = 2;
  request.parallel_seeds = 2;
  const std::vector<vrp::SweepRun> runs = vrp::run_sweep(inst, dist, request);

  const std::string summary = vrp::sweep_summary_to_json("/out/sweep-711", runs, request, 12.5, "config/x.json");
  for (const char* key : {"\"seeds\": 2", "\"parallel_seeds\": 2", "\"best_total_px\"", "\"mean_total_px\"",
                          "\"seed\": 1", "\"seed\": 2", "\"backend\": \"tbb-seeds\""}) {
    INFO(key);
    REQUIRE(summary.find(key) != std::string::npos);
  }
  const std::string needle = "\"total_px\"";
  int occurrences = 0;
  for (std::size_t pos = summary.find(needle); pos != std::string::npos; pos = summary.find(needle, pos + 1)) ++occurrences;
  REQUIRE(occurrences == 2);

  const std::string described = vrp::describe_sweep(runs, request, 12.5);
  REQUIRE(described.find("seeds           : 1..2") != std::string::npos);
  REQUIRE(described.find("seed 2") != std::string::npos);
}

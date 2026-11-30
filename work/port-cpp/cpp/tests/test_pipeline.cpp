#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "test_data_dir.hpp"
#include "vrp/io/csv.hpp"
#include "vrp/pipeline/report.hpp"

TEST_CASE("summarize reproduces the audited 7-Eleven instance facts") {
  const auto dir = vrp_test::data_dir();
  const vrp::Instance inst = vrp::io::load_instance_dir(dir);
  const vrp::DistanceMatrix dist = vrp::io::load_distance_matrix_csv(dir / "distance_matrix.csv");

  const vrp::PipelineReport report = vrp::summarize(inst, dist);
  REQUIRE(report.node_count == 189);
  REQUIRE(report.store_count == 188);
  REQUIRE(report.capacity == 500);
  REQUIRE(report.total_demand == 3200.0);
  REQUIRE(report.implied_minimum_vehicles == 7);
  REQUIRE(report.min_pair_px == 15.0);
  REQUIRE(report.max_pair_px == 3661.0);
  REQUIRE(report.mean_pair_px == Catch::Approx(1470.52).margin(0.05));
  REQUIRE(vrp::render_report(report).find("nodes") != std::string::npos);
}

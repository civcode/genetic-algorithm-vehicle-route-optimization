#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "test_data_dir.hpp"
#include "vrp/io/csv.hpp"
#include "vrp/pipeline/parity.hpp"

namespace {

struct Subject {
  vrp::Instance instance;
  vrp::DistanceMatrix dist;
};

double legacy_euclidean(const vrp::Point& a, const vrp::Point& b) {
  // Mirrors the archived arithmetic sqrt(dRow^2 + dCol^2) instead of hypot, so benchmark parity is
  // not polluted by library differences.
  const double dr = a.row_px - b.row_px;
  const double dc = a.col_px - b.col_px;
  return std::sqrt(dr * dr + dc * dc);
}

Subject load_711() {
  const auto dir = vrp_test::data_dir();
  Subject subject;
  subject.instance = vrp::io::load_instance_csv(dir / "instance.csv");
  subject.instance.capacity = vrp::io::read_json_int(dir / "instance_meta.json", "capacity", 0);
  subject.dist = vrp::io::load_distance_matrix_csv(dir / "distance_matrix.csv");
  return subject;
}

Subject load_benchmark(const std::string& name) {
  const auto dir = vrp_test::data_dir() / "benchmarks";
  Subject subject;
  subject.instance = vrp::io::load_instance_csv(dir / (name + ".instance.csv"));
  subject.dist = vrp::io::load_distance_matrix_csv(dir / (name + ".matrix.csv"));
  subject.instance.capacity = vrp::io::read_json_int(dir / (name + ".meta.json"), "capacity", 0);
  return subject;
}

Subject load_edge_case(const vrp::io::GoldenInstance& golden) {
  Subject subject;
  subject.instance.node_count = golden.n + 1;
  subject.instance.capacity = golden.capacity;
  subject.instance.coords = golden.coords;
  subject.instance.demand = golden.demand;
  subject.dist = vrp::DistanceMatrix(static_cast<std::size_t>(golden.n) + 1);
  for (int i = 0; i <= golden.n; ++i) {
    for (int j = 0; j <= golden.n; ++j) {
      subject.dist.set(i, j, legacy_euclidean(golden.coords[static_cast<std::size_t>(i)],
                                             golden.coords[static_cast<std::size_t>(j)]));
    }
  }
  return subject;
}

}  // namespace

TEST_CASE("V4: the splitting DP reproduces every archived golden split") {
  const auto reference = vrp::io::resolve_reference_dir("");
  const std::vector<vrp::io::SplitGoldenRow> rows = vrp::io::load_split_golden(reference / "split_golden.csv");
  REQUIRE(rows.size() >= 240);

  std::map<std::string, std::vector<vrp::io::SplitGoldenRow>> by_instance;
  for (const auto& row : rows) by_instance[row.instance].push_back(row);

  std::map<std::string, vrp::io::GoldenInstance> edge_cases;
  for (const auto& golden : vrp::io::load_golden_instances(reference / "split_golden_instances.csv")) {
    edge_cases[golden.name] = golden;
  }

  int compared = 0;
  int failed = 0;
  int skipped_checks = 0;
  double max_cost = 0.0;
  double max_length = 0.0;
  std::string failure;

  for (const auto& [name, group] : by_instance) {
    Subject subject;
    if (name == "711") {
      subject = load_711();
    } else if (name.rfind("edge_", 0) == 0) {
      REQUIRE(edge_cases.count(name) == 1);
      subject = load_edge_case(edge_cases[name]);
    } else {
      subject = load_benchmark(name);
    }

    const vrp::SplitParity parity = vrp::compare_split_with_golden(group, subject.instance, subject.dist);
    compared += parity.rows_compared;
    failed += parity.rows_failed;
    skipped_checks += parity.rows_without_extraction_check;
    max_cost = std::max(max_cost, parity.max_cost_delta_px);
    max_length = std::max(max_length, parity.max_trip_length_delta_px);
    if (failure.empty() && !parity.first_failure.empty()) failure = name + " -> " + parity.first_failure;

    INFO("instance " << name << ": " << parity.rows_compared << " rows, " << parity.rows_failed << " failed");
    INFO(vrp::render_split_parity(parity));
    REQUIRE(parity.ok);
  }

  INFO("total rows: " << compared << ", failures: " << failed << ", first failure: " << failure);
  REQUIRE(failed == 0);
  REQUIRE(compared == static_cast<int>(rows.size()));
  REQUIRE(max_cost < 1e-6);
  REQUIRE(max_length < 1e-6);

  // Cross-check accounting. 11 rows are infeasible in the legacy sense (no trips to compare), and 2
  // rows hit a legacy portability quirk: extractVRP_Solution.m allocates trip{1..n} and then writes
  // trip{tours+1}, relying on MATLAB's implicit cell growth, which Octave refuses. The splitter values
  // (cumCost and P) are golden for all of those rows either way.
  int cell_growth_quirks = 0;
  int infeasible_skips = 0;
  for (const auto& row : rows) {
    if (row.extraction_check.find("out of bound") != std::string::npos) ++cell_growth_quirks;
    if (row.extraction_check == "skipped: infeasible") ++infeasible_skips;
  }
  REQUIRE(infeasible_skips == 11);
  REQUIRE(cell_growth_quirks == 2);
  REQUIRE(skipped_checks == infeasible_skips + cell_growth_quirks);
}

TEST_CASE("golden rows cover capacity-only and all three extended constraint variants") {
  const auto reference = vrp::io::resolve_reference_dir("");
  const auto rows = vrp::io::load_split_golden(reference / "split_golden.csv");
  int capacity = 0;
  int open = 0;
  int distance = 0;
  int time = 0;
  int infeasible = 0;
  for (const auto& row : rows) {
    if (row.variant == "capacity") ++capacity;
    else if (row.variant == "extended_open") ++open;
    else if (row.variant == "extended_distance") ++distance;
    else if (row.variant == "extended_time") ++time;
    if (row.expected_cum_cost_px >= 1e90) ++infeasible;
  }
  REQUIRE(capacity > 80);
  REQUIRE(open > 80);
  REQUIRE(distance >= 13);
  REQUIRE(time >= 7);
  REQUIRE(infeasible >= 10);
}

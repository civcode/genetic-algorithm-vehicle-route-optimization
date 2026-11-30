#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;

#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "vrp/io/json.hpp"
#include "vrp/io/results.hpp"
#include "vrp/io/sha256.hpp"
#include "vrp/pipeline/pipeline.hpp"

namespace {

vrp::Instance tiny_instance() {
  vrp::Instance inst;
  inst.node_count = 6;            // depot 0 + five stores
  inst.capacity = 10;
  inst.demand = {0.0, 4.0, 3.0, 5.0, 2.0, 6.0};
  inst.coords = {{0, 0}, {0, 10}, {1, 10}, {2, 10}, {0, 20}, {1, 20}};
  return inst;
}

vrp::DistanceMatrix tiny_matrix() {
  const vrp::Point p[6] = {{0, 0}, {0, 10}, {1, 10}, {2, 10}, {0, 20}, {1, 20}};
  vrp::DistanceMatrix dist(6);
  for (vrp::NodeId i = 0; i < 6; ++i) {
    for (vrp::NodeId j = 0; j < 6; ++j) {
      const double d_row = p[i].row_px - p[j].row_px;
      const double d_col = p[i].col_px - p[j].col_px;
      dist.set(i, j, std::sqrt(d_row * d_row + d_col * d_col));
    }
  }
  return dist;
}

vrp::PipelineConfig tiny_config() {
  vrp::PipelineConfig config;
  config.name = "tiny";
  config.seed = 20261130;
  config.history_stride = 5;
  config.split.capacity = 10.0;
  for (vrp::GaConfig* stage : {&config.tsp, &config.vrp, &config.trips}) {
    stage->population_size = 10;
    stage->generations = 25;
    stage->inversion_mutation_rate = 0.1;
    stage->enable_two_opt = false;
  }
  config.vrp.init_mode = "Seeded";
  config.trips.generations = 10;
  return config;
}

std::string read_text(const std::filesystem::path& path) {
  std::ifstream in(path);
  std::stringstream buffer;
  buffer << in.rdbuf();
  return buffer.str();
}

}  // namespace

TEST_CASE("frozen data digests match the Python checksum manifest") {
  // The C++ provenance hashes and the Python `vrptools checksums` manifest must agree, otherwise a run
  // recorded by vrp-cli could not be matched to the data contract that produced it.
  const std::filesystem::path reference = VRP_TEST_REFERENCE_DIR;
  const std::filesystem::path manifest = reference / "checksums.txt";
  REQUIRE(std::filesystem::exists(manifest));

  // Manifest entries are repository-relative and always point under work/port-cpp/, so anchoring that
  // suffix on the port root works both in a host checkout and inside the container (/work).
  const std::filesystem::path port_root = reference.parent_path();

  std::ifstream in(manifest);
  std::string line;
  int checked = 0;
  int listed = 0;
  while (std::getline(in, line)) {
    const std::size_t split = line.find("  ");
    if (split == std::string::npos) continue;
    const std::string digest = line.substr(0, split);
    const std::string relative = line.substr(split + 2);
    ++listed;
    // Paths in the manifest are relative to the repository root (work/port-cpp/... suffix).
    const std::string prefix = "work/port-cpp/";
    const std::size_t anchor = relative.find(prefix);
    if (anchor == std::string::npos) continue;
    const std::filesystem::path file = port_root / relative.substr(anchor + prefix.size());
    INFO(file.string());
    REQUIRE(std::filesystem::exists(file));
    REQUIRE(vrp::io::sha256_file(file) == digest);
    ++checked;
  }
  // Entries under work/port-cpp/ are the frozen contracts and the reference pack; the rest are the
  // committed legacy MATLAB sources, which the C++ side hashes only for provenance, not for validation.
  REQUIRE(listed > 100);
  REQUIRE(checked > 50);
  REQUIRE(checked <= listed);
}

TEST_CASE("the built-in sha256 matches the published test vectors") {
  // FIPS 180-4 example digests; run.json provenance depends on this being correct.
  REQUIRE(vrp::io::sha256_hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  REQUIRE(vrp::io::sha256_hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  const std::string long_input(1000, 'a');
  REQUIRE(vrp::io::sha256_hex(long_input).size() == 64u);
}

TEST_CASE("run.json, solution.json and solution.csv describe the same run") {
  const vrp::Instance inst = tiny_instance();
  const vrp::DistanceMatrix dist = tiny_matrix();
  const vrp::PipelineConfig config = tiny_config();

  const vrp::PipelineResult result = vrp::run_pipeline(inst, dist, config, vrp::ExecutionPolicy::Sequential);
  REQUIRE(result.routes.size() >= 2u);   // total demand 20 with capacity 10 needs at least two trips

  const std::filesystem::path out = std::filesystem::temp_directory_path() / "vrp-artifacts";
  vrp::io::RunProvenance provenance;
  provenance.config_path = "inline-tiny-config";
  provenance.config_sha256 = vrp::io::sha256_hex("inline-tiny-config");
  provenance.data_digest = vrp::io::sha256_hex("tiny-data");

  const auto written = vrp::io::write_results(out, result, provenance, inst, dist, "tiny");
  REQUIRE(written.size() == 3u);
  for (const auto& path : written) REQUIRE(std::filesystem::exists(path));

  const vrp::io::JsonValue run = vrp::io::parse_json(read_text(out / "run.json"));
  REQUIRE(run.at("schema_version").as_int() == 1);
  REQUIRE(run.at("tool").at("name").as_string() == "vrp-cli");
  REQUIRE_FALSE(run.at("tool").at("version").as_string().empty());
  REQUIRE(run.at("instance").at("nodes").as_int() == 6);
  REQUIRE(run.at("instance").at("total_demand").as_double() == Approx(20.0).margin(1e-9));
  REQUIRE(run.at("provenance").at("config_sha256").as_string() == provenance.config_sha256);
  REQUIRE(run.at("provenance").at("data_digest").as_string() == provenance.data_digest);
  REQUIRE(run.at("runtime").at("backend").as_string() == "sequential");
  REQUIRE(run.at("runtime").at("seed").as_int() == static_cast<int>(config.seed));
  REQUIRE(run.at("results").at("total_px").as_double() == Approx(result.total_cost_px).margin(1e-6));
  REQUIRE(run.at("results").at("trips").as_int() == static_cast<int>(result.routes.size()));
  REQUIRE(run.at("stages").items().size() == 3u);

  // Stage reports carry the convergence history the Python tooling plots in milestone M6.
  const vrp::io::JsonValue stages = run.at("stages");
  for (const auto& stage : stages.items()) {
    REQUIRE(stage.at("evaluations").as_int() > 0);
    REQUIRE_FALSE(stage.at("history").items().empty());
    REQUIRE(stage.at("history").items().back().at("generation").as_int() > 0);
  }

  const vrp::io::JsonValue solution = vrp::io::parse_json(read_text(out / "solution.json"));
  REQUIRE(solution.at("trips").as_int() == static_cast<int>(result.routes.size()));
  REQUIRE(solution.at("total_px").as_double() == Approx(result.total_cost_px).margin(1e-6));
  REQUIRE(solution.at("units").at("cost").as_string() == "map pixel");

  double json_total = 0.0;
  for (const auto& route : solution.at("routes").items()) {
    double leg_sum = 0.0;
    for (const auto& leg : route.at("legs").items()) {
      const vrp::NodeId from = leg.at("from_id").as_int();
      const vrp::NodeId to = leg.at("to_id").as_int();
      REQUIRE(leg.at("leg_px").as_double() == Approx(dist.at(from, to)).margin(1e-9));
      leg_sum += leg.at("leg_px").as_double();
    }
    json_total += leg_sum;
    REQUIRE(route.at("tour_distance_px").as_double() == Approx(leg_sum).margin(1e-6));
    REQUIRE(route.at("truck_demand").as_double() <= 10.0 + 1e-9);
    REQUIRE(route.at("operating_time_h").as_double() > 0.0);
  }
  REQUIRE(json_total == Approx(result.total_cost_px).margin(1e-6));

  // solution.csv: header contract plus one row per leg, and the leg distances must sum per route.
  const std::string csv = read_text(out / "solution.csv");
  const std::string header = "route_id,seq,from_id,to_id,leg_px,load_cum,truck_demand\n";
  REQUIRE(csv.rfind(header, 0) == 0);

  std::size_t rows = 0;
  std::size_t expected_legs = 0;
  for (const auto& route : result.routes) expected_legs += route.nodes.size() - 1;
  for (char c : csv) rows += c == '\n' ? 1 : 0;
  REQUIRE(rows == expected_legs + 1u);   // header + leg rows
}

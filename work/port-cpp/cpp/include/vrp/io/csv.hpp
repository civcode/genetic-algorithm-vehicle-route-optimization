#pragma once

#include <filesystem>
#include <string>

#include "vrp/core/types.hpp"
#include "vrp/graph/matrix.hpp"
#include "vrp/graph/road_graph.hpp"

namespace vrp::io {

// Reads data/instance.csv (id,role,row_px,col_px,demand). Depot must be id 0.
Instance load_instance_csv(const std::filesystem::path& path);

// Reads data/distance_matrix.csv (header row with empty first cell, then n rows).
DistanceMatrix load_distance_matrix_csv(const std::filesystem::path& path);

// Deliberately tiny JSON helper: extracts one numeric field by key from a flat object.
// Enough for instance_meta.json; pulls in no third-party JSON dependency.
int read_json_int(const std::filesystem::path& path, const std::string& key, int fallback);

std::vector<RoadNode> load_road_nodes_csv(const std::filesystem::path& path);
std::vector<RoadEdge> load_road_edges_csv(const std::filesystem::path& path);
std::vector<RoadNodeId> load_store_to_node_csv(const std::filesystem::path& path);

struct OptPathReference {
  std::vector<double> distance_px;       // -1 marks unreachable, exactly as the legacy file
  std::vector<RoadNodeId> predecessor;   // legacy 1-based id, 0 means "none"
};
OptPathReference load_optpath_reference(const std::filesystem::path& min_length_csv,
                                       const std::filesystem::path& predecessors_csv);

// reference/split_golden_instances.csv: the synthetic splitting cases in canonical depot-first form.
struct GoldenInstance {
  std::string name;
  int n = 0;
  int capacity = 0;
  std::vector<Point> coords;    // index 0 is the depot
  std::vector<double> demand;   // index 0 (depot) is 0
};
std::vector<GoldenInstance> load_golden_instances(const std::filesystem::path& path);

// reference/split_golden.csv: legacy splitting results to reproduce (gate V4).
struct SplitGoldenRow {
  std::string instance;
  std::string variant;             // capacity | extended_open | extended_distance | extended_time
  std::string extraction_check;    // "ok" or why the legacy extractVRP_Solution cross-check skipped
  int n = 0;
  int capacity = 0;
  double D = 0.0;
  double T = 0.0;
  double k1 = 0.0;
  double k2 = 0.0;
  std::vector<NodeId> order;                  // canonical store order (legacy store index == canonical)
  double expected_cum_cost_px = 0.0;          // 1e100 means the legacy splitter called it infeasible
  std::vector<int> expected_p_legacy;         // legacy P(1..n+1)
  std::vector<std::vector<int>> expected_trips;  // canonical ids, depot-prefixed (no closing depot)
  std::vector<double> expected_trip_lengths_px;
};
std::vector<SplitGoldenRow> load_split_golden(const std::filesystem::path& path);

std::filesystem::path resolve_data_dir(const std::string& from_option);
std::filesystem::path resolve_reference_dir(const std::string& from_option);

// instance.csv + capacity from instance_meta.json, in one call (the contract is a pair).
Instance load_instance_dir(const std::filesystem::path& data_dir);

// Resolves a named instance ("711" or a benchmark name) against the data contract directory and loads
// it, returning the files it came from so run.json can hash exactly those inputs.
struct LoadedInstance {
  Instance instance;
  std::string name;
  std::vector<std::filesystem::path> data_files;
};

LoadedInstance load_instance_by_name(const std::string& name);

}  // namespace vrp::io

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

std::filesystem::path resolve_data_dir(const std::string& from_option);
std::filesystem::path resolve_reference_dir(const std::string& from_option);

// instance.csv + capacity from instance_meta.json, in one call (the contract is a pair).
Instance load_instance_dir(const std::filesystem::path& data_dir);

}  // namespace vrp::io

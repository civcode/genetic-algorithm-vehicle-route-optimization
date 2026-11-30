#pragma once

#include <filesystem>
#include <string>

#include "vrp/core/types.hpp"
#include "vrp/graph/matrix.hpp"

namespace vrp::io {

// Reads data/instance.csv (id,role,row_px,col_px,demand). Depot must be id 0.
Instance load_instance_csv(const std::filesystem::path& path);

// Reads data/distance_matrix.csv (header row with empty first cell, then n rows).
DistanceMatrix load_distance_matrix_csv(const std::filesystem::path& path);

// Deliberately tiny JSON helper: extracts one numeric field by key from a flat object.
// Enough for instance_meta.json; pulls in no third-party JSON dependency.
int read_json_int(const std::filesystem::path& path, const std::string& key, int fallback);

std::filesystem::path resolve_data_dir(const std::string& from_option);

// instance.csv + capacity from instance_meta.json, in one call (the contract is a pair).
Instance load_instance_dir(const std::filesystem::path& data_dir);

}  // namespace vrp::io

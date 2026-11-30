#pragma once

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "vrp/graph/matrix.hpp"
#include "vrp/io/json.hpp"
#include "vrp/pipeline/pipeline.hpp"

namespace vrp::io {

// Provenance inputs for the artifacts: which config file and which data files produced the run.
struct RunProvenance {
  std::string config_path;
  std::string config_sha256;
  std::vector<std::pair<std::string, std::string>> data_files;   // name -> sha256
  std::string data_digest;                                       // sha256 over the concatenated hashes
};

RunProvenance make_provenance(const std::filesystem::path& config_path,
                              const std::vector<std::filesystem::path>& data_files);

// run.json, solution.json and solution.csv (concept §4.2). Returns the paths written.
std::vector<std::filesystem::path> write_results(const std::filesystem::path& out_dir,
                                                 const PipelineResult& result, const RunProvenance& provenance,
                                                 const Instance& inst, const DistanceMatrix& dist,
                                                 const std::string& instance_name);

// solution.csv contract: route_id,seq,from_id,to_id,leg_px,load_cum,truck_demand
std::string render_solution_csv(const PipelineResult& result, const Instance& inst, const DistanceMatrix& dist);
JsonValue solution_to_json(const PipelineResult& result, const Instance& inst, const DistanceMatrix& dist,
                           const RunProvenance& provenance);
JsonValue run_metadata_to_json(const PipelineResult& result, const RunProvenance& provenance,
                               const Instance& inst, const std::string& instance_name);

}  // namespace vrp::io

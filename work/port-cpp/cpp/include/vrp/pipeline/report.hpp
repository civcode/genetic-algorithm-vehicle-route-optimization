#pragma once

#include <string>

#include "vrp/core/types.hpp"
#include "vrp/graph/matrix.hpp"

namespace vrp {

struct PipelineReport {
  int node_count = 0;
  int store_count = 0;
  double total_demand = 0.0;
  int capacity = 0;
  int implied_minimum_vehicles = 0;
  double min_pair_px = 0.0;
  double max_pair_px = 0.0;
  double mean_pair_px = 0.0;
  std::string data_dir;
  std::string toolchain;
};

PipelineReport summarize(const Instance& inst, const DistanceMatrix& dist);
std::string render_report(const PipelineReport& report);

}  // namespace vrp

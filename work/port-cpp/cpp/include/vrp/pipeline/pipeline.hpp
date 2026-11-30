#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "vrp/core/limits.hpp"
#include "vrp/core/types.hpp"
#include "vrp/genetic/engine.hpp"
#include "vrp/genetic/ga_config.hpp"
#include "vrp/graph/matrix.hpp"
#include "vrp/parallel/execution.hpp"
#include "vrp/vrp/split.hpp"

namespace vrp {

// One configuration per stage, mirroring the archived three-stage run:
//   1. TSP over all stores (ga_solver_V5.m)
//   2. VRP cyclic sequence whose fitness is the splitting DP (ga_solver_vrp_V2.m)
//   3. per-trip tour optimisation (a ga_solver_V5 run per extracted trip)
struct PipelineConfig {
  std::string name = "custom";
  GaConfig tsp;
  GaConfig vrp;
  GaConfig trips;
  SplitOptions split;
  CostLimits limits;
  TimeModel time_model;
  int history_stride = 100;
  std::string instance = "711";
  std::uint64_t seed = 0;
  std::string backend = "sequential";
  int threads = 0;                 // 0 = let the backend decide
};

struct StageReport {
  std::string name;
  int population_size = 0;
  int generations = 0;
  long long evaluations = 0;
  double wall_ms = 0.0;
  double best_px = 0.0;
  std::vector<GenerationRecord> history;     // subsampled by history_stride
  std::string init_mode;
  bool two_opt_enabled = false;
};

struct PipelineResult {
  std::vector<NodeId> tsp_order;             // stores only, depot brackets the tour
  double tsp_cost_px = 0.0;
  SplitResult split_before_trip_opt;         // stage-2 split, before stage 3 reorders each trip
  std::vector<Route> routes;                 // stage-3 result, depot-bracketed
  std::vector<double> route_lengths_px;
  double total_cost_px = 0.0;
  std::vector<std::string> limit_violations;
  std::vector<StageReport> stages;
  std::uint64_t seed = 0;
  std::string backend;
  int threads = 1;
  double wall_ms = 0.0;
  long long evaluations = 0;
  PipelineConfig config;
};

// last_stage selects how far the archived three-stage run goes: 1 = TSP only, 2 = plus the VRP split,
// 3 = plus the per-trip optimisation (the full pipeline).
PipelineResult run_pipeline(const Instance& inst, const DistanceMatrix& dist, const PipelineConfig& config,
                            ExecutionPolicy policy, int last_stage = 3);

std::string describe_pipeline(const PipelineResult& result);

}  // namespace vrp

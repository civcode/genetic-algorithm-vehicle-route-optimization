#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "vrp/core/types.hpp"
#include "vrp/graph/matrix.hpp"
#include "vrp/pipeline/pipeline.hpp"

namespace vrp {

// A sweep is the same configuration run over a list of seeds. Seeds are independent by construction - every
// RNG stream is keyed by the seed - so this is the one axis of the search that parallelises without any
// determinism risk, and it is the axis the quality gates actually depend on (V5/V6 are statistics over runs).
struct SweepRequest {
  PipelineConfig base;
  std::uint64_t seed_base = 0;
  int seeds = 1;              // seed_base, seed_base + 1, ... seed_base + seeds - 1
  int parallel_seeds = 0;     // 0 = one seed after another; > 0 = this many seeds concurrently
  int last_stage = 3;
};

struct SweepRun {
  std::uint64_t seed = 0;
  PipelineResult result;
};

// With parallel_seeds > 0 the seeds run concurrently and each individual pipeline stays sequential, which
// is what makes a swept run bit-identical to that seed run on its own. The per-seed PipelineResult then
// reports backend "tbb-seeds" and the sweep's worker count, so the artifacts say how the work was spread.
std::vector<SweepRun> run_sweep(const Instance& inst, const DistanceMatrix& dist, const SweepRequest& request);

std::string describe_sweep(const std::vector<SweepRun>& runs, const SweepRequest& request, double wall_ms);

std::string sweep_summary_to_json(const std::filesystem::path& out_dir, const std::vector<SweepRun>& runs,
                                  const SweepRequest& request, double wall_ms, const std::string& config_path);

std::filesystem::path write_sweep_summary(const std::filesystem::path& out_dir, const std::vector<SweepRun>& runs,
                                          const SweepRequest& request, double wall_ms,
                                          const std::string& config_path);

}  // namespace vrp

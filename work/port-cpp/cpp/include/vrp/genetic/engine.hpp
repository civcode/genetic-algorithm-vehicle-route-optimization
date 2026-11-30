#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "vrp/core/types.hpp"
#include "vrp/genetic/chromosome.hpp"
#include "vrp/genetic/ga_config.hpp"
#include "vrp/parallel/execution.hpp"

namespace vrp {

// A chromosome is a permutation of the canonical store ids (the depot is implicit and brackets the
// tour). The archived solver permuted all nodes including the depot; that deviation is documented in
// docs/SESSION_NOTES.md and cannot improve an optimum (triangle inequality at the depot).
using OrderCost = std::function<double(const std::vector<NodeId>& order)>;
using LocalImprove = std::function<std::vector<NodeId>(const std::vector<NodeId>& order, double cost)>;

struct GenerationRecord {
  int generation = 0;
  double best_px = 0.0;
  double mean_px = 0.0;
  double worst_px = 0.0;
  double swap_rate = 0.0;
  double inversion_rate = 0.0;
};

struct GaResult {
  std::vector<NodeId> best_order;
  double best_cost_px = 0.0;
  std::vector<GenerationRecord> history;
  Population final_population;
  std::vector<double> final_costs;
  long long evaluations = 0;
  double wall_ms = 0.0;
  GaConfig config_used;
};

// One engine for both stages, with pluggable fitness (concept §12 decision 9).
//
// Semantics mirrored from ga_solver_V5.m / ga_solver_vrp_V2.m:
//   roulette on inverse cost, even number of crossover parents, two sorted cut points, greedy child
//   replacement against min(parent1, parent2) with an additional ticket-rate acceptance, swap and
//   inversion mutation, optional periodic 2-opt.
// Deliberate deviations: generations are double-buffered (next population is built from reads of the
// current one only) and every random draw is keyed, so results do not depend on evaluation order.
GaResult run_ga(const std::vector<NodeId>& stores, const GaConfig& config, const OrderCost& cost_fn,
                const LocalImprove& local_improve, std::uint64_t seed, ExecutionPolicy policy,
                const Population* seeded_population = nullptr);

}  // namespace vrp

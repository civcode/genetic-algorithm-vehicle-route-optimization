#pragma once

#include <string>
#include <vector>

#include "vrp/core/limits.hpp"
#include "vrp/core/types.hpp"
#include "vrp/graph/matrix.hpp"

namespace vrp {

// Which archived splitter to mirror.
//   CapacityOnly  == splittingAlgorithm.m      (this is what the legacy GA fitness path calls)
//   Extended      == splittingAlgorithmExtended.m, whose time test is `cost * k1 < T`: the
//                    documented k2 per-stop term is NOT part of the archived constraint.
enum class SplitMode { CapacityOnly, Extended };

struct SplitOptions {
  DemandUnits capacity = 0.0;
  SplitMode mode = SplitMode::CapacityOnly;
  Pixel max_route_length_px = 0.0;      // legacy D, only used when mode == Extended
  double max_operating_hours = 0.0;     // legacy T, only used when mode == Extended
  TimeModel time_model;                 // k1 / k2
};

struct SplitResult {
  std::vector<Route> routes;            // depot ... stores ... depot, ordered like extractVRP_Solution
  std::vector<double> route_lengths_px; // getTruckPathLength per route, same order
  std::vector<int> predecessor;         // DP table P, canonical: P[b] = start index of segment ending at b
  Pixel total_length_px = 0.0;          // cumCost = V(n)
  bool infeasible = false;              // legacy sentinel V(n) = 1e100
};

// Exact mirror of the archived splitting algorithm.
//
// Input contract: `store_order` is a permutation of the canonical stores 1..n-1 (no depot), i.e. the
// legacy storeIdx without its depot entry; the legacy index i maps to the same canonical index i and
// the legacy depot index n+1 maps to canonical 0 (verified against xMain_tests_benchmark2.m and
// ga_solver_vrp_V2.m, see reference/split_golden.csv).
//
// The DP keeps the legacy incremental cost update (telescoping depot legs) rather than recomputing a
// tour cost per segment, because that is what reproduces the legacy values including rounding.
SplitResult split_cyclic_sequence(const Instance& inst, const DistanceMatrix& dist,
                                 const std::vector<NodeId>& store_order, const SplitOptions& options);

// Legacy sentinel, kept visible for tests and reporting.
inline constexpr double kLegacyInfeasibleCost = 1e100;

}  // namespace vrp

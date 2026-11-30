#pragma once

#include <string>

#include "vrp/graph/matrix.hpp"
#include "vrp/graph/road_graph.hpp"
#include "vrp/io/csv.hpp"

namespace vrp {

// Tolerances are frozen in reference/: V1 compares against the legacy tree rebuilt from the same
// double-precision edge weights (exact), V2 against the archived uint16 matrix (±1 px).
struct GraphParity {
  int reference_nodes = 0;
  int unreachable_rebuilt = 0;
  int unreachable_reference = 0;
  double max_tree_diff_px = 0.0;
  double predecessor_agreement = 0.0;      // fraction of reachable nodes with identical predecessor
  double max_matrix_diff_px = 0.0;
  double mean_matrix_diff_px = 0.0;
  double share_within_1px = 0.0;
  double edge_weight_csv_deviation_px = 0.0;
  bool ok = false;
  std::string failure;
};

GraphParity compare_with_reference(const ShortestPathTree& tree, const io::OptPathReference& reference,
                                   const DistanceMatrix& rebuilt, const DistanceMatrix& stored,
                                   double tree_tolerance_px = 1e-6, double matrix_tolerance_px = 1.0);

std::string render_parity(const GraphParity& parity);

// Gate V4: the C++ splitting DP against values produced by the archived MATLAB splitters.
struct SplitParity {
  int rows_compared = 0;
  int rows_failed = 0;
  int rows_without_extraction_check = 0;   // legacy extractVRP_Solution could not be cross-checked
  double max_cost_delta_px = 0.0;
  double max_trip_length_delta_px = 0.0;
  bool predecessors_match = true;
  bool trips_match = true;
  bool infeasibility_matches = true;
  std::string first_failure;
  bool ok = false;
};

// Every golden row carries its own instance name; the caller supplies the matching instance and
// distance matrix, so benchmark rows are checked against data/benchmarks/<name>.*.csv.
SplitParity compare_split_with_golden(const std::vector<io::SplitGoldenRow>& rows, const Instance& inst,
                                     const DistanceMatrix& dist);

std::string render_split_parity(const SplitParity& parity);

}  // namespace vrp

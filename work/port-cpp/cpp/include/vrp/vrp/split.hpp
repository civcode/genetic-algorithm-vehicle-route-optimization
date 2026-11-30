#pragma once

#include <vector>

#include "vrp/core/types.hpp"
#include "vrp/graph/matrix.hpp"

namespace vrp {

struct SplitOptions {
  int capacity = 0;          // enforced constraint in the legacy GA fitness path
  int vehicle_count = 0;     // 0 means "derive like the legacy splitter"
  bool return_to_depot = true;
};

struct SplitResult {
  std::vector<Route> routes;
  double total_length_px = 0.0;
};

// Seam for the splitting DP. Implemented in milestone M4, where it must reproduce the legacy
// splittingAlgorithm values regenerated through octave-parity (gate V4).
SplitResult split_cyclic_sequence(const Instance& inst, const DistanceMatrix& dist,
                                  const std::vector<NodeId>& cyclic_order, const SplitOptions& options);

}  // namespace vrp

#pragma once

#include <string>
#include <vector>

#include "vrp/core/types.hpp"
#include "vrp/graph/matrix.hpp"

namespace vrp {

// Gate V3. getTruckPathLength.m defines the cost as depot -> first store, all consecutive store
// legs, then last store -> depot. The argument is therefore a permutation of the stores only.
// Internally everything is double; the legacy published values were integers.
double cyclic_tour_length_px(const DistanceMatrix& dist, const std::vector<NodeId>& store_order);

// Same arithmetic without the permutation validation, for hot loops (two-opt, splitter).
double path_length_px(const DistanceMatrix& dist, const std::vector<NodeId>& store_order);

// Rejects orders that are not a permutation of stores 1..n-1 (no depot, no duplicates, no gaps).
bool validate_cyclic_order(const DistanceMatrix& dist, const std::vector<NodeId>& cyclic_order,
                          std::string& error);

}  // namespace vrp

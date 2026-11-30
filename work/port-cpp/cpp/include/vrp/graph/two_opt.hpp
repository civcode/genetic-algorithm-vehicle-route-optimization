#pragma once

#include <vector>

#include "vrp/core/types.hpp"
#include "vrp/graph/matrix.hpp"

namespace vrp {

// Nearest-neighbour index lists, the equivalent of the archived increasingDistMatrix /
// increasingDistIdxMatrix globals used by two_opt_search.m (sorted distances per node, self excluded).
struct NeighbourIndex {
  std::vector<std::vector<double>> distance;   // distance[node][k], ascending
  std::vector<std::vector<NodeId>> node;       // node[node][k]
  std::size_t size() const { return node.size(); }
};

NeighbourIndex build_neighbour_index(const DistanceMatrix& dist);

struct TwoOptResult {
  std::vector<NodeId> tour;
  double length_px = 0.0;
  int passes = 0;
  bool flipped = false;
};

// Mirrors two_opt_search.m: repeated passes over consecutive tour edges, each edge examined against
// the k nearest neighbours of its second city (closer ones only), first improving rearrangement
// applied immediately, one reversed pass when a pass yields nothing, stop when neither direction helps.
TwoOptResult two_opt_search(const std::vector<NodeId>& tour, double tour_length_px, const DistanceMatrix& dist,
                            const NeighbourIndex& neighbours, int neighbours_to_check);

}  // namespace vrp

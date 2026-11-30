#pragma once

#include <cstddef>
#include <vector>

#include "vrp/core/types.hpp"
#include "vrp/graph/matrix.hpp"

namespace vrp {

struct RoadNode {
  RoadNodeId id = 0;          // legacy 1-based id, kept for traceability against MATLAB
  Point coord;
};

struct RoadEdge {
  RoadNodeId u = 0;
  RoadNodeId v = 0;
  double csv_length_px = 0.0;  // as written in road_edges.csv (6 decimals)
};

struct RoadGraph {
  std::vector<Point> nodes;                 // index = legacy id - 1
  std::vector<std::size_t> row_start;       // CSR: adjacency of node i is [row_start[i], row_start[i+1])
  std::vector<std::size_t> neighbour;       // legacy id - 1
  std::vector<double> weight;               // recomputed from coordinates, never from the CSV text

  std::size_t node_count() const { return nodes.size(); }
  std::size_t edge_count() const { return weight.size() / 2; }
};

// Weights are hypot(dRow, dCol) from the node coordinates. The archived matrix used double
// arithmetic; reproducing optPathData exactly requires the same, so the 6-decimal CSV weight is
// only a cross-check (max_deviation reports the largest disagreement).
RoadGraph build_road_graph(const std::vector<RoadNode>& nodes, const std::vector<RoadEdge>& edges,
                           double* max_csv_deviation = nullptr);

struct ShortestPathTree {
  std::vector<double> distance_px;   // kUnknownDistance when unreachable
  std::vector<RoadNodeId> predecessor;  // legacy id, or 0 when none
  RoadNodeId source_id = 0;
};

// Binary-heap Dijkstra over the undirected road skeleton.
ShortestPathTree dijkstra_tree(const RoadGraph& graph, RoadNodeId source_id);

// Path from the tree source to target (legacy ids, source first). Empty when unreachable.
std::vector<RoadNodeId> reconstruct_path(const ShortestPathTree& tree, RoadNodeId target_id);

// 189 x 189 store-store matrix rebuilt from the road skeleton (canonical index order).
DistanceMatrix store_matrix_from_graph(const RoadGraph& graph, const std::vector<RoadNodeId>& store_nodes);

}  // namespace vrp

#include "vrp/graph/road_graph.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <stdexcept>
#include <utility>
#include <vector>

namespace vrp {
namespace {

double leg_length(const Point& a, const Point& b) {
  const double dr = a.row_px - b.row_px;
  const double dc = a.col_px - b.col_px;
  return std::hypot(dr, dc);
}

constexpr double kInfinity = std::numeric_limits<double>::infinity();

struct RawArc {
  std::size_t from;
  std::size_t to;
  double weight;
};

}  // namespace

RoadGraph build_road_graph(const std::vector<RoadNode>& nodes, const std::vector<RoadEdge>& edges,
                           double* max_csv_deviation) {
  RoadGraph graph;
  graph.nodes.reserve(nodes.size());
  for (const RoadNode& node : nodes) graph.nodes.push_back(node.coord);

  const std::size_t n = graph.nodes.size();
  std::vector<RawArc> arcs;
  arcs.reserve(edges.size() * 2);
  std::vector<std::size_t> degree(n, 0);

  double worst = 0.0;
  for (const RoadEdge& edge : edges) {
    if (edge.u <= 0 || edge.v <= 0 || static_cast<std::size_t>(edge.u) > n ||
        static_cast<std::size_t>(edge.v) > n) {
      throw std::out_of_range("road edge references an unknown node");
    }
    const std::size_t a = static_cast<std::size_t>(edge.u) - 1;
    const std::size_t b = static_cast<std::size_t>(edge.v) - 1;
    if (a == b) continue;
    const double exact = leg_length(graph.nodes[a], graph.nodes[b]);
    worst = std::max(worst, std::fabs(exact - edge.csv_length_px));
    arcs.push_back({a, b, exact});
    arcs.push_back({b, a, exact});
    ++degree[a];
    ++degree[b];
  }

  std::vector<std::size_t> offset(n + 1, 0);
  for (std::size_t i = 0; i < n; ++i) offset[i + 1] = offset[i] + degree[i];

  // Bucket the arcs by source node, then order each adjacency list by neighbour id so a rebuilt
  // graph never depends on the input edge order.
  std::vector<std::pair<std::size_t, double>> adjacency(arcs.size());
  std::vector<std::size_t> fill = offset;
  for (const RawArc& arc : arcs) adjacency[fill[arc.from]++] = {arc.to, arc.weight};

  for (std::size_t i = 0; i < n; ++i) {
    const auto begin = adjacency.begin() + static_cast<std::ptrdiff_t>(offset[i]);
    const auto end = adjacency.begin() + static_cast<std::ptrdiff_t>(offset[i + 1]);
    std::sort(begin, end,
              [](const std::pair<std::size_t, double>& a, const std::pair<std::size_t, double>& b) {
                return a.first < b.first;
              });
  }

  graph.row_start = offset;
  graph.neighbour.reserve(adjacency.size());
  graph.weight.reserve(adjacency.size());
  for (const auto& entry : adjacency) {
    graph.neighbour.push_back(entry.first);
    graph.weight.push_back(entry.second);
  }

  if (max_csv_deviation != nullptr) *max_csv_deviation = worst;
  return graph;
}

ShortestPathTree dijkstra_tree(const RoadGraph& graph, RoadNodeId source_id) {
  const std::size_t n = graph.node_count();
  if (source_id <= 0 || static_cast<std::size_t>(source_id) > n) {
    throw std::out_of_range("dijkstra source is not a road node");
  }

  ShortestPathTree tree;
  tree.distance_px.assign(n, kInfinity);
  tree.predecessor.assign(n, 0);
  tree.source_id = source_id;

  using Item = std::pair<double, std::size_t>;
  std::priority_queue<Item, std::vector<Item>, std::greater<Item>> heap;
  const std::size_t source = static_cast<std::size_t>(source_id) - 1;
  tree.distance_px[source] = 0.0;
  heap.push({0.0, source});

  while (!heap.empty()) {
    const Item top = heap.top();
    heap.pop();
    const std::size_t node = top.second;
    if (top.first > tree.distance_px[node]) continue;   // stale heap entry
    for (std::size_t k = graph.row_start[node]; k < graph.row_start[node + 1]; ++k) {
      const std::size_t next = graph.neighbour[k];
      const double candidate = top.first + graph.weight[k];
      if (candidate < tree.distance_px[next]) {
        tree.distance_px[next] = candidate;
        tree.predecessor[next] = static_cast<RoadNodeId>(node + 1);
        heap.push({candidate, next});
      }
    }
  }

  for (double& value : tree.distance_px) {
    if (value == kInfinity) value = kUnknownDistance;
  }
  return tree;
}

std::vector<RoadNodeId> reconstruct_path(const ShortestPathTree& tree, RoadNodeId target_id) {
  std::vector<RoadNodeId> path;
  if (target_id <= 0 || static_cast<std::size_t>(target_id) > tree.distance_px.size()) return path;
  if (tree.distance_px[static_cast<std::size_t>(target_id) - 1] == kUnknownDistance) return path;

  RoadNodeId node = target_id;
  while (node > 0) {
    path.push_back(node);
    if (node == tree.source_id) break;
    node = tree.predecessor[static_cast<std::size_t>(node) - 1];
  }
  std::reverse(path.begin(), path.end());
  return path;
}

DistanceMatrix store_matrix_from_graph(const RoadGraph& graph, const std::vector<RoadNodeId>& store_nodes) {
  const std::size_t m = store_nodes.size();
  DistanceMatrix matrix(m);
  for (std::size_t i = 0; i < m; ++i) {
    const ShortestPathTree tree = dijkstra_tree(graph, store_nodes[i]);
    for (std::size_t j = 0; j < m; ++j) {
      matrix.set(static_cast<NodeId>(i), static_cast<NodeId>(j),
                 tree.distance_px[static_cast<std::size_t>(store_nodes[j]) - 1]);
    }
  }
  return matrix;
}

}  // namespace vrp

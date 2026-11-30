#include "vrp/pipeline/parity.hpp"

#include <cmath>
#include <iomanip>
#include <sstream>

namespace vrp {

GraphParity compare_with_reference(const ShortestPathTree& tree, const io::OptPathReference& reference,
                                   const DistanceMatrix& rebuilt, const DistanceMatrix& stored,
                                   double tree_tolerance_px, double matrix_tolerance_px) {
  GraphParity out;
  out.reference_nodes = static_cast<int>(reference.distance_px.size());

  const std::size_t n = std::min(tree.distance_px.size(), reference.distance_px.size());
  int compared = 0;
  int pred_compared = 0;
  int pred_match = 0;
  for (std::size_t i = 0; i < n; ++i) {
    const double legacy = reference.distance_px[i];
    const double mine = tree.distance_px[i];
    if (legacy < 0.0) {
      ++out.unreachable_reference;
      if (mine < 0.0) ++out.unreachable_rebuilt;
      continue;
    }
    if (mine < 0.0) {
      out.failure = "node " + std::to_string(i + 1) + " reachable in the legacy tree but not in the rebuild";
      out.ok = false;
      return out;
    }
    ++compared;
    out.max_tree_diff_px = std::max(out.max_tree_diff_px, std::fabs(mine - legacy));
    if (reference.predecessor[i] > 0) {
      ++pred_compared;
      if (reference.predecessor[i] == tree.predecessor[i]) ++pred_match;
    }
  }
  for (std::size_t i = 0; i < tree.distance_px.size(); ++i) {
    if (tree.distance_px[i] < 0.0 && i < reference.distance_px.size() && reference.distance_px[i] >= 0.0) {
      ++out.unreachable_rebuilt;   // extra unreachable node
    }
  }
  if (compared > 0) out.predecessor_agreement = static_cast<double>(pred_match) / static_cast<double>(pred_compared);

  const std::size_t m = std::min(rebuilt.size(), stored.size());
  double sum = 0.0;
  std::size_t pairs = 0;
  std::size_t within = 0;
  for (std::size_t i = 0; i < m; ++i) {
    for (std::size_t j = i + 1; j < m; ++j) {
      const double delta = std::fabs(rebuilt.at(static_cast<NodeId>(i), static_cast<NodeId>(j)) -
                                     stored.at(static_cast<NodeId>(i), static_cast<NodeId>(j)));
      out.max_matrix_diff_px = std::max(out.max_matrix_diff_px, delta);
      sum += delta;
      ++pairs;
      if (delta <= 1.0) ++within;
    }
  }
  if (pairs > 0) {
    out.mean_matrix_diff_px = sum / static_cast<double>(pairs);
    out.share_within_1px = static_cast<double>(within) / static_cast<double>(pairs);
  }

  out.ok = out.max_tree_diff_px <= tree_tolerance_px && out.predecessor_agreement >= 0.999 &&
           out.unreachable_rebuilt == out.unreachable_reference &&
           out.max_matrix_diff_px <= matrix_tolerance_px &&
           (rebuilt.size() == stored.size());
  if (!out.ok && out.failure.empty()) {
    std::ostringstream reason;
    reason << "tree diff " << out.max_tree_diff_px << " px (tolerance " << tree_tolerance_px
           << "), predecessor agreement " << out.predecessor_agreement << ", unreachable "
           << out.unreachable_rebuilt << " vs " << out.unreachable_reference << ", matrix diff "
           << out.max_matrix_diff_px << " px (tolerance " << matrix_tolerance_px << ")";
    out.failure = reason.str();
  }
  return out;
}

std::string render_parity(const GraphParity& p) {
  std::ostringstream out;
  out << std::fixed << std::setprecision(6)
      << "  reference nodes   : " << p.reference_nodes << "\n"
      << "  tree max diff     : " << p.max_tree_diff_px << " px\n"
      << "  predecessors      : " << p.predecessor_agreement * 100.0 << " %\n"
      << "  unreachable       : " << p.unreachable_rebuilt << " (legacy " << p.unreachable_reference << ")\n"
      << std::setprecision(3)
      << "  matrix max diff   : " << p.max_matrix_diff_px << " px\n"
      << "  matrix mean diff  : " << p.mean_matrix_diff_px << " px\n"
      << "  matrix within 1px : " << p.share_within_1px * 100.0 << " %\n"
      << std::setprecision(9)
      << "  csv weight dev.   : " << p.edge_weight_csv_deviation_px << " px\n"
      << "  parity            : " << (p.ok ? "OK" : "FAILED") << (p.failure.empty() ? "" : " - " + p.failure);
  return out.str();
}

}  // namespace vrp

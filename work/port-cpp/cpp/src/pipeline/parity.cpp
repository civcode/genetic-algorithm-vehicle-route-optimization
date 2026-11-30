#include "vrp/pipeline/parity.hpp"

#include <algorithm>
#include <cmath>

#include "vrp/vrp/split.hpp"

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


namespace {

double tolerance_for(double magnitude) {
  return 1e-9 * std::max(1.0, std::fabs(magnitude));
}

}  // namespace

SplitParity compare_split_with_golden(const std::vector<io::SplitGoldenRow>& rows, const Instance& inst,
                                     const DistanceMatrix& dist) {
  SplitParity parity;
  for (const io::SplitGoldenRow& row : rows) {
    if (row.n != inst.node_count - 1) {
      if (parity.first_failure.empty()) {
        parity.first_failure = row.instance + ": n=" + std::to_string(row.n) + " but instance has " +
                               std::to_string(inst.node_count - 1) + " stores";
      }
      ++parity.rows_failed;
      continue;
    }

    SplitOptions options;
    options.capacity = static_cast<double>(row.capacity);
    options.max_route_length_px = row.D;
    options.max_operating_hours = row.T;
    options.time_model.k1_hours_per_px = row.k1;
    options.time_model.k2_hours_per_stop = row.k2;
    options.mode = row.variant == "capacity" ? SplitMode::CapacityOnly : SplitMode::Extended;

    const SplitResult result = split_cyclic_sequence(inst, dist, row.order, options);
    ++parity.rows_compared;
    if (!row.extraction_check.empty() && row.extraction_check != "ok") ++parity.rows_without_extraction_check;

    const bool expected_infeasible = row.expected_cum_cost_px >= 1e90;
    if (expected_infeasible != result.infeasible) {
      parity.infeasibility_matches = false;
      ++parity.rows_failed;
      if (parity.first_failure.empty()) {
        parity.first_failure = row.instance + "/" + row.variant + ": infeasibility mismatch (legacy " +
                               (expected_infeasible ? "infeasible" : "feasible") + ", port " +
                               (result.infeasible ? "infeasible" : "feasible") + ")";
      }
      continue;
    }
    if (expected_infeasible) continue;

    const double cost_tolerance = tolerance_for(row.expected_cum_cost_px);
    const double cost_delta = std::fabs(result.total_length_px - row.expected_cum_cost_px);
    parity.max_cost_delta_px = std::max(parity.max_cost_delta_px, cost_delta);

    // Legacy P(j), j = 2..n+1, holds i-1; canonical P[b] = legacy P(b+1) - 1.
    for (int b = 1; b <= row.n; ++b) {
      const int expected = row.expected_p_legacy[static_cast<std::size_t>(b)] - 1;
      if (result.predecessor[static_cast<std::size_t>(b)] != expected) {
        parity.trips_match = false;
        parity.predecessors_match = false;
        ++parity.rows_failed;
        if (parity.first_failure.empty()) {
          parity.first_failure = row.instance + "/" + row.variant + ": predecessor differs at b=" +
                                 std::to_string(b) + " (legacy " + std::to_string(expected) + ", port " +
                                 std::to_string(result.predecessor[static_cast<std::size_t>(b)]) + ")";
        }
        break;
      }
    }

    if (result.routes.size() != row.expected_trips.size()) {
      parity.trips_match = false;
      ++parity.rows_failed;
      if (parity.first_failure.empty()) {
        parity.first_failure = row.instance + "/" + row.variant + ": " + std::to_string(row.expected_trips.size()) +
                               " legacy trips vs " + std::to_string(result.routes.size()) + " port trips";
      }
      continue;
    }

    bool row_ok = cost_delta <= cost_tolerance;
    if (!row_ok && parity.first_failure.empty()) {
      parity.first_failure = row.instance + "/" + row.variant + ": cost delta " + std::to_string(cost_delta) +
                             " px exceeds tolerance " + std::to_string(cost_tolerance) + " px";
    }
    for (std::size_t t = 0; t < result.routes.size(); ++t) {
      const std::vector<int>& expected_trip = row.expected_trips[t];
      // Golden trips are depot-prefixed only; port routes are closed with a trailing depot.
      const std::size_t open_length = result.routes[t].nodes.size() - 1;
      if (expected_trip.size() != open_length) {
        parity.trips_match = false;
        row_ok = false;
        ++parity.rows_failed;
        if (parity.first_failure.empty()) {
          parity.first_failure = row.instance + "/" + row.variant + ": trip " + std::to_string(t) +
                                 " has " + std::to_string(expected_trip.size()) + " entries vs " +
                                 std::to_string(open_length);
        }
        break;
      }
      for (std::size_t k = 0; k < open_length; ++k) {
        if (result.routes[t].nodes[k] != expected_trip[k]) {
          parity.trips_match = false;
          row_ok = false;
          ++parity.rows_failed;
          if (parity.first_failure.empty()) {
            parity.first_failure = row.instance + "/" + row.variant + ": trip " + std::to_string(t) +
                                   " membership differs at position " + std::to_string(k);
          }
          break;
        }
      }
      const double length_tolerance = tolerance_for(row.expected_trip_lengths_px[t]);
      const double length_delta = std::fabs(result.route_lengths_px[t] - row.expected_trip_lengths_px[t]);
      parity.max_trip_length_delta_px = std::max(parity.max_trip_length_delta_px, length_delta);
      if (length_delta > length_tolerance) {
        row_ok = false;
        ++parity.rows_failed;
        if (parity.first_failure.empty()) {
          parity.first_failure = row.instance + "/" + row.variant + ": trip " + std::to_string(t) +
                                 " length delta " + std::to_string(length_delta) + " px";
        }
      }
    }
    if (!row_ok && parity.rows_failed == 0) ++parity.rows_failed;
  }

  parity.ok = parity.rows_failed == 0 && parity.rows_compared > 0 && parity.predecessors_match &&
              parity.trips_match && parity.infeasibility_matches;
  return parity;
}

std::string render_split_parity(const SplitParity& p) {
  std::ostringstream out;
  out << std::fixed << std::setprecision(12)
      << "  golden rows       : " << p.rows_compared << " compared, " << p.rows_failed << " failed\n"
      << "  extraction checks : " << p.rows_without_extraction_check << " rows without the legacy cross-check\n"
      << "  max cost delta    : " << p.max_cost_delta_px << " px\n"
      << "  max trip delta    : " << p.max_trip_length_delta_px << " px\n"
      << "  predecessors      : " << (p.predecessors_match ? "identical" : "MISMATCH") << "\n"
      << "  trip membership   : " << (p.trips_match ? "identical" : "MISMATCH") << "\n"
      << "  infeasibility     : " << (p.infeasibility_matches ? "identical" : "MISMATCH") << "\n"
      << "  parity            : " << (p.ok ? "OK" : "FAILED") << (p.first_failure.empty() ? "" : " - " + p.first_failure);
  return out.str();
}

}  // namespace vrp

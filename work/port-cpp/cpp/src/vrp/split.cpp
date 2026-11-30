#include "vrp/vrp/split.hpp"

#include <stdexcept>

#include "vrp/graph/tour.hpp"

namespace vrp {

SplitResult split_cyclic_sequence(const Instance& inst, const DistanceMatrix& dist,
                                 const std::vector<NodeId>& store_order, const SplitOptions& options) {
  const int n = static_cast<int>(store_order.size());
  if (n <= 0) throw std::invalid_argument("splitting needs at least one store");
  if (options.capacity <= 0.0) throw std::invalid_argument("splitting needs a positive capacity");
  if (static_cast<int>(dist.size()) != inst.node_count) {
    throw std::invalid_argument("distance matrix and instance sizes disagree");
  }
  std::string order_error;
  if (!validate_cyclic_order(dist, store_order, order_error)) {
    throw std::invalid_argument("store order is invalid: " + order_error);
  }

  const bool extended = options.mode == SplitMode::Extended;
  const DemandUnits W = options.capacity;

  // V[b] = best cost for covering the first b stores, b = 0..n. Legacy V(1) .. V(n+1).
  std::vector<double> V(static_cast<std::size_t>(n) + 1, kLegacyInfeasibleCost);
  std::vector<int> P(static_cast<std::size_t>(n) + 1, 0);
  V[0] = 0.0;

  const auto demand_of = [&](int position) -> DemandUnits {
    return inst.demand[static_cast<std::size_t>(store_order[static_cast<std::size_t>(position)])];
  };
  const auto node_of = [&](int position) -> NodeId {
    return store_order[static_cast<std::size_t>(position)];
  };

  for (int a = 0; a < n; ++a) {
    DemandUnits load = 0.0;
    double cost = 0.0;
    for (int b = a + 1; b <= n; ++b) {
      // Legacy loop guard: evaluated before the next store is loaded, with cost from the previous
      // iteration. CapacityOnly has no distance or time guard.
      if (load >= W) break;
      if (extended && !(cost < options.max_route_length_px && cost * options.time_model.k1_hours_per_px <
                                                    options.max_operating_hours)) {
        break;
      }

      load += demand_of(b - 1);

      if (b - 1 == a) {
        cost = 2.0 * dist.at(kDepotId, node_of(a));
      } else {
        const NodeId previous = node_of(b - 2);
        const NodeId current = node_of(b - 1);
        cost = cost - dist.at(kDepotId, previous) + dist.at(previous, current) + dist.at(kDepotId, current);
      }

      const bool accepted = load <= W && (!extended || (cost <= options.max_route_length_px &&
                                                         cost * options.time_model.k1_hours_per_px <
                                                             options.max_operating_hours));
      if (!accepted) break;   // legacy: j is not advanced, so the loop terminates

      if (V[static_cast<std::size_t>(a)] + cost < V[static_cast<std::size_t>(b)]) {
        V[static_cast<std::size_t>(b)] = V[static_cast<std::size_t>(a)] + cost;
        P[static_cast<std::size_t>(b)] = a;   // legacy P(j) = i - 1  ->  canonical start index a
      }
    }
  }

  SplitResult result;
  result.predecessor = P;
  result.total_length_px = V[static_cast<std::size_t>(n)];
  result.infeasible = result.total_length_px >= 1e90;

  if (!result.infeasible) {
    // extractVRP_Solution.m walks the predecessor table backwards and drops its trailing junk trip;
    // the loop below produces the same trips without creating that trip.
    int b = n;
    while (b > 0) {
      const int a = P[static_cast<std::size_t>(b)];
      Route route;
      route.nodes.push_back(kDepotId);
      for (int position = a; position < b; ++position) {
        route.nodes.push_back(node_of(position));
      }
      route.nodes.push_back(kDepotId);
      const std::vector<NodeId> stores(route.nodes.begin() + 1, route.nodes.end() - 1);
      route.length_px = cyclic_tour_length_px(dist, stores);
      for (const NodeId store : stores) route.demand += inst.demand[static_cast<std::size_t>(store)];
      result.route_lengths_px.push_back(route.length_px);
      result.routes.push_back(std::move(route));
      b = a;
    }
  }
  return result;
}

}  // namespace vrp

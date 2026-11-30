#include "vrp/graph/tour.hpp"

#include <algorithm>
#include <stdexcept>
#include <vector>

namespace vrp {

double cyclic_tour_length_px(const DistanceMatrix& dist, const std::vector<NodeId>& store_order) {
  std::string error;
  if (!validate_cyclic_order(dist, store_order, error)) {
    throw std::invalid_argument("invalid cyclic order: " + error);
  }
  return path_length_px(dist, store_order);
}

bool validate_cyclic_order(const DistanceMatrix& dist, const std::vector<NodeId>& cyclic_order,
                           std::string& error) {
  const int stores = static_cast<int>(dist.size()) - 1;
  if (stores <= 0) {
    error = "distance matrix has no stores";
    return false;
  }
  if (static_cast<int>(cyclic_order.size()) != stores) {
    error = "cyclic order has " + std::to_string(cyclic_order.size()) + " entries, expected " +
            std::to_string(stores);
    return false;
  }
  std::vector<NodeId> sorted = cyclic_order;
  std::sort(sorted.begin(), sorted.end());
  if (sorted.front() < 1 || sorted.back() != stores) {
    error = "cyclic order must contain stores only (1.." + std::to_string(stores) + ")";
    return false;
  }
  if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end()) {
    error = "cyclic order contains duplicate stores";
    return false;
  }
  for (int i = 0; i < stores; ++i) {
    if (sorted[static_cast<std::size_t>(i)] != i + 1) {
      error = "cyclic order is not a permutation of 1.." + std::to_string(stores);
      return false;
    }
  }
  return true;
}

double path_length_px(const DistanceMatrix& dist, const std::vector<NodeId>& store_order) {
  // getTruckPathLength.m: depot -> first store, every consecutive store leg, last store -> depot.
  const std::size_t m = store_order.size();
  if (m == 0) return 0.0;
  double total = dist.at(kDepotId, store_order[0]);
  for (std::size_t i = 0; i + 1 < m; ++i) total += dist.at(store_order[i], store_order[i + 1]);
  total += dist.at(store_order[m - 1], kDepotId);
  return total;
}

}  // namespace vrp

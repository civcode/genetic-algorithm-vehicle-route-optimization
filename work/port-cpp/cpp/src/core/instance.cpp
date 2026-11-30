#include "vrp/core/instance.hpp"

#include <cmath>

namespace vrp {

bool validate_instance(const Instance& inst, std::string& error) {
  if (inst.node_count <= 1) {
    error = "instance needs a depot and at least one store";
    return false;
  }
  if (static_cast<int>(inst.coords.size()) != inst.node_count) {
    error = "coords size " + std::to_string(inst.coords.size()) + " != node_count " +
            std::to_string(inst.node_count);
    return false;
  }
  if (static_cast<int>(inst.demand.size()) != inst.node_count) {
    error = "demand size " + std::to_string(inst.demand.size()) + " != node_count " +
            std::to_string(inst.node_count);
    return false;
  }
  if (inst.capacity <= 0) {
    error = "capacity must be positive";
    return false;
  }
  if (inst.demand[0] != 0.0) {
    error = "depot demand must be 0";
    return false;
  }
  for (int i = 1; i < inst.node_count; ++i) {
    if (inst.demand[i] <= 0.0) {
      error = "store " + std::to_string(i) + " has non-positive demand";
      return false;
    }
    if (inst.demand[i] > inst.capacity) {
      error = "store " + std::to_string(i) + " demand exceeds vehicle capacity";
      return false;
    }
  }
  return true;
}

double total_demand(const Instance& inst) {
  double sum = 0.0;
  for (const double d : inst.demand) sum += d;
  return sum;
}

int implied_minimum_vehicles(const Instance& inst) {
  if (inst.capacity <= 0) return 0;
  return static_cast<int>(std::ceil(total_demand(inst) / inst.capacity));
}

}  // namespace vrp

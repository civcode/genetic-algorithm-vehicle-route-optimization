#include "vrp/core/limits.hpp"

namespace vrp {

double operating_hours(Pixel distance_px, int stops, const TimeModel& model) {
  return distance_px * model.k1_hours_per_px + static_cast<double>(stops) * model.k2_hours_per_stop;
}

std::string limit_violation(const Route& route, const CostLimits& limits, const TimeModel& time_model) {
  if (limits.enforce_distance && route.length_px > limits.max_route_length_px) {
    return "route length " + std::to_string(route.length_px) + " px exceeds D = " +
           std::to_string(limits.max_route_length_px) + " px";
  }
  if (limits.enforce_time) {
    const int stops = static_cast<int>(route.nodes.size()) - 2;   // depot ... depot
    const double hours = operating_hours(route.length_px, stops, time_model);
    if (hours > limits.max_operating_hours) {
      return "operating time " + std::to_string(hours) + " h exceeds T = " +
             std::to_string(limits.max_operating_hours) + " h";
    }
  }
  return "";
}

}  // namespace vrp

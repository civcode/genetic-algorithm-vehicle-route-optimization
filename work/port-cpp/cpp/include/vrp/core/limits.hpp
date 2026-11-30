#pragma once

#include <string>

#include "vrp/core/types.hpp"

namespace vrp {

// Unit policy (concept §4.3): map pixels are the authoritative cost unit. Kilometres exist only
// through a calibrated px_per_km, and integerisation happens at output time, never inside the
// optimisation. These types exist to keep that boundary visible at compile time.
using Pixel = double;
using Currency = double;      // legacy benchmark costs are unit-less "cost" values
using DemandUnits = double;

struct Capacity {
  DemandUnits units = 0.0;
};

// Vehicle range D and operating time T. Present in the legacy model but NOT binding in the legacy
// GA fitness path (docs/SESSION_NOTES.md); they stay optional limits in the port.
struct CostLimits {
  bool enforce_distance = false;
  bool enforce_time = false;
  Pixel max_route_length_px = 0.0;
  double max_operating_hours = 0.0;
};

// Legacy time hypothesis: hours = distance_px * k1 + stops * k2 (reference/published_results.json).
struct TimeModel {
  double k1_hours_per_px = 0.001;
  double k2_hours_per_stop = 0.01;
};

double operating_hours(Pixel distance_px, int stops, const TimeModel& model);

// Reports the first violated limit, empty string when the route is within all enabled limits.
std::string limit_violation(const Route& route, const CostLimits& limits, const TimeModel& time_model);

}  // namespace vrp

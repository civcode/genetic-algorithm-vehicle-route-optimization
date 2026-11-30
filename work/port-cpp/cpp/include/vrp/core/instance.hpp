#pragma once

#include <string>

#include "vrp/core/types.hpp"

namespace vrp {

// Structural validation only; physical validation lives in vrptools (V0) and gate V7 in C++.
bool validate_instance(const Instance& inst, std::string& error);
double total_demand(const Instance& inst);
int implied_minimum_vehicles(const Instance& inst);

}  // namespace vrp

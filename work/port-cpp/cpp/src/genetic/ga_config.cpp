#include "vrp/genetic/ga_config.hpp"

#include <sstream>

namespace vrp {

bool validate_ga_config(const GaConfig& config, std::string& error) {
  if (config.population_size < 2) {
    error = "population_size must be at least 2";
    return false;
  }
  if (config.generations < 0) {
    error = "generations must not be negative (0 disables the stage)";
    return false;
  }
  if (config.crossover_rate < 0.0 || config.crossover_rate > 1.0) {
    error = "crossover_rate must be within [0, 1]";
    return false;
  }
  if (config.swap_mutation_rate < 0.0 || config.swap_mutation_rate > 1.0) {
    error = "swap_mutation_rate must be within [0, 1]";
    return false;
  }
  if (config.inversion_mutation_rate < 0.0 || config.inversion_mutation_rate > 1.0) {
    error = "inversion_mutation_rate must be within [0, 1]";
    return false;
  }
  if (config.swap_mutation_rate + config.inversion_mutation_rate > 1.0) {
    error = "mutation rates must not exceed 1.0 in total";
    return false;
  }
  if (config.ticket_rate < 0.0 || config.ticket_rate > 1.0) {
    error = "ticket_rate must be within [0, 1]";
    return false;
  }
  if (config.two_opt_period < 1) {
    error = "two_opt_period must be at least 1";
    return false;
  }
  if (config.neighbours_to_check < 1) {
    error = "neighbours_to_check must be at least 1";
    return false;
  }
  if (config.init_mode != "RandomPermutation" && config.init_mode != "NearestNeighbour" && config.init_mode != "Seeded") {
    error = "init_mode must be RandomPermutation, NearestNeighbour or Seeded (got '" + config.init_mode + "')";
    return false;
  }
  return true;
}

std::string describe_ga_config(const GaConfig& config) {
  std::ostringstream out;
  out << "population=" << config.population_size << " generations=" << config.generations
      << " crossover=" << config.crossover_rate << " swap=" << config.swap_mutation_rate
      << " inversion=" << config.inversion_mutation_rate << " ticket=" << config.ticket_rate
      << " init=" << config.init_mode << " two_opt=" << (config.enable_two_opt ? "on" : "off");
  return out.str();
}

}  // namespace vrp

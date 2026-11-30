#include "vrp/genetic/genetic_config.hpp"

#include <sstream>

namespace vrp {

bool validate_genetic_config(const GeneticConfig& cfg, std::string& error) {
  if (cfg.population_size < 2) {
    error = "population_size must be at least 2";
    return false;
  }
  if (cfg.generations < 1) {
    error = "generations must be positive";
    return false;
  }
  if (cfg.crossover_rate < 0.0 || cfg.crossover_rate > 1.0) {
    error = "crossover_rate must be within [0, 1]";
    return false;
  }
  if (cfg.swap_mutation_rate < 0.0 || cfg.swap_mutation_rate > 1.0) {
    error = "swap_mutation_rate must be within [0, 1]";
    return false;
  }
  if (cfg.inversion_mutation_rate < 0.0 || cfg.inversion_mutation_rate > 1.0) {
    error = "inversion_mutation_rate must be within [0, 1]";
    return false;
  }
  if (cfg.swap_mutation_rate + cfg.inversion_mutation_rate > 1.0) {
    error = "mutation probabilities must not exceed 1.0 in total";
    return false;
  }
  return true;
}

std::string describe_genetic_config(const GeneticConfig& cfg) {
  std::ostringstream out;
  out << "population=" << cfg.population_size << " generations=" << cfg.generations
      << " crossover=" << cfg.crossover_rate << " swap=" << cfg.swap_mutation_rate
      << " inversion=" << cfg.inversion_mutation_rate;
  return out.str();
}

}  // namespace vrp

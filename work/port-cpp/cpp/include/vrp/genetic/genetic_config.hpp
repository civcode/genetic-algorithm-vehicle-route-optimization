#pragma once

#include <string>

namespace vrp {

// GA settings only; no operator logic yet (milestones M5/M7). The numbers are the parity question
// of reference/config_legacy.json (archived code vs final presentation).
struct GeneticConfig {
  int population_size = 0;
  int generations = 0;
  double crossover_rate = 0.0;
  double swap_mutation_rate = 0.0;
  double inversion_mutation_rate = 0.0;
};

bool validate_genetic_config(const GeneticConfig& cfg, std::string& error);
std::string describe_genetic_config(const GeneticConfig& cfg);

}  // namespace vrp

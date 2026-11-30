#pragma once

#include <string>

namespace vrp {

// GA settings mirroring the archived operators. The adaptive schedule and the ticket-rate escalation
// are present in the archived source but commented out, so they default to off: mode A parity must
// describe the solver that was actually shipped (docs/SESSION_NOTES.md).
struct GaConfig {
  int population_size = 20;
  int generations = 1000;
  double crossover_rate = 0.8;
  double swap_mutation_rate = 0.0005;
  double inversion_mutation_rate = 0.07;
  double ticket_rate = 0.1;             // ticketRateInit in ga_solver_V5.m
  bool enable_swap_mutation = true;
  bool enable_inversion_mutation = true;
  bool enable_two_opt = false;
  int two_opt_period = 1;               // period_two_opt
  int neighbours_to_check = 5;
  bool adaptive_mutation = false;       // commented out in the archived code
  int period_alt = 5;
  double swap_mutation_delta = 0.0;
  double ticket_rate_high = 0.2;
  std::string init_mode = "RandomPermutation";   // RandomPermutation | NearestNeighbour | Seeded
};

bool validate_ga_config(const GaConfig& config, std::string& error);
std::string describe_ga_config(const GaConfig& config);

}  // namespace vrp

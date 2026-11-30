#include <catch2/catch_test_macros.hpp>

#include "vrp/genetic/ga_config.hpp"

TEST_CASE("archived and deck configurations both validate") {
  vrp::GaConfig deck;
  deck.population_size = 20;
  deck.generations = 250000;
  deck.crossover_rate = 0.5;
  deck.swap_mutation_rate = 0.0005;
  deck.inversion_mutation_rate = 0.07;
  std::string error;
  REQUIRE(vrp::validate_ga_config(deck, error));
  REQUIRE(vrp::describe_ga_config(deck).find("population=20") != std::string::npos);

  vrp::GaConfig archived = deck;
  archived.generations = 1000;
  REQUIRE(vrp::validate_ga_config(archived, error));

  // generations == 0 is legal: it switches a stage off (stage 3 may be skipped).
  archived.generations = 0;
  REQUIRE(vrp::validate_ga_config(archived, error));
}

TEST_CASE("broken GA configuration is rejected") {
  std::string error;
  vrp::GaConfig bad;
  bad.population_size = 1;
  REQUIRE_FALSE(vrp::validate_ga_config(bad, error));
  error.clear();

  bad = vrp::GaConfig{};
  bad.generations = -1;
  REQUIRE_FALSE(vrp::validate_ga_config(bad, error));

  bad = vrp::GaConfig{};
  bad.crossover_rate = 1.5;
  REQUIRE_FALSE(vrp::validate_ga_config(bad, error));

  bad = vrp::GaConfig{};
  bad.swap_mutation_rate = 0.7;
  bad.inversion_mutation_rate = 0.7;
  REQUIRE_FALSE(vrp::validate_ga_config(bad, error));

  bad = vrp::GaConfig{};
  bad.init_mode = "SimulatedAnnealing";
  REQUIRE_FALSE(vrp::validate_ga_config(bad, error));
}

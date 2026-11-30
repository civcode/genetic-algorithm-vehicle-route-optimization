#include <catch2/catch_test_macros.hpp>

#include "vrp/genetic/genetic_config.hpp"

TEST_CASE("legacy deck configuration is accepted") {
  const vrp::GeneticConfig cfg{20, 250000, 0.5, 0.0005, 0.07};
  std::string error;
  REQUIRE(vrp::validate_genetic_config(cfg, error));
  REQUIRE(vrp::describe_genetic_config(cfg).find("population=20") != std::string::npos);
}

TEST_CASE("broken GA configuration is rejected") {
  std::string error;
  REQUIRE_FALSE(vrp::validate_genetic_config({1, 100, 0.5, 0.0, 0.0}, error));
  REQUIRE_FALSE(vrp::validate_genetic_config({20, 0, 0.5, 0.0, 0.0}, error));
  REQUIRE_FALSE(vrp::validate_genetic_config({20, 100, 1.5, 0.0, 0.0}, error));
  REQUIRE_FALSE(vrp::validate_genetic_config({20, 100, 0.5, 0.7, 0.7}, error));
}

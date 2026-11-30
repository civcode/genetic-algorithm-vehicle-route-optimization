#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;

#include <filesystem>
#include <string>
#include <fstream>
#include <sstream>

#include "vrp/io/config.hpp"
#include "vrp/io/csv.hpp"
#include "vrp/io/json.hpp"

#ifndef VRP_TEST_CONFIG_DIR
#define VRP_TEST_CONFIG_DIR "."
#endif

#ifndef VRP_TEST_REFERENCE_DIR
#define VRP_TEST_REFERENCE_DIR "."
#endif

namespace {

std::filesystem::path config_dir() { return VRP_TEST_CONFIG_DIR; }

std::filesystem::path reference_dir() {
  // Same resolution order the CLI uses, so the test works in the container and in a host build.
  try {
    return vrp::io::resolve_reference_dir("");
  } catch (const std::exception&) {
    return VRP_TEST_REFERENCE_DIR;
  }
}

std::string read_text(const std::filesystem::path& path) {
  std::ifstream in(path);
  std::stringstream buffer;
  buffer << in.rdbuf();
  return buffer.str();
}

}  // namespace

TEST_CASE("parity_code matches the archived driver settings") {
  const vrp::PipelineConfig config = vrp::io::load_run_config(config_dir() / "parity_code.json");

  REQUIRE(config.instance == "711");
  REQUIRE(config.backend == "sequential");

  // xMain_tests_711.m: population 20 in all three stages, generations 1000 / 100000 / 1000.
  REQUIRE(config.tsp.population_size == 20);
  REQUIRE(config.vrp.population_size == 20);
  REQUIRE(config.trips.population_size == 20);
  REQUIRE(config.tsp.generations == 1000);
  REQUIRE(config.vrp.generations == 100000);
  REQUIRE(config.trips.generations == 1000);

  // crossoverRate 0.5 / 0.6 / 0.5, ticketRateInit 0.2 / 0.1 / 0.2
  REQUIRE(config.tsp.crossover_rate == Approx(0.5).margin(1e-12));
  REQUIRE(config.vrp.crossover_rate == Approx(0.6).margin(1e-12));
  REQUIRE(config.trips.crossover_rate == Approx(0.5).margin(1e-12));
  REQUIRE(config.tsp.ticket_rate == Approx(0.2).margin(1e-12));
  REQUIRE(config.vrp.ticket_rate == Approx(0.1).margin(1e-12));
  REQUIRE(config.trips.ticket_rate == Approx(0.2).margin(1e-12));

  // mutationProbSwapInit 0.0005 / 0.001 / 0.0005, mutationProbInversion 0.07 / 0.08 / 0.07
  REQUIRE(config.tsp.swap_mutation_rate == Approx(0.0005).margin(1e-12));
  REQUIRE(config.vrp.swap_mutation_rate == Approx(0.001).margin(1e-12));
  REQUIRE(config.trips.swap_mutation_rate == Approx(0.0005).margin(1e-12));
  REQUIRE(config.tsp.inversion_mutation_rate == Approx(0.07).margin(1e-12));
  REQUIRE(config.vrp.inversion_mutation_rate == Approx(0.08).margin(1e-12));
  REQUIRE(config.trips.inversion_mutation_rate == Approx(0.07).margin(1e-12));

  // populationInitMode 'NearestNeighbour' before stage 1, 'RandomPermutation' before stage 3.
  REQUIRE(config.tsp.init_mode == "NearestNeighbour");
  REQUIRE(config.trips.init_mode == "RandomPermutation");

  // p.two_opt_search = 0 and pL.two_opt_search = 0: 2-opt is off in the active configuration.
  REQUIRE_FALSE(config.tsp.enable_two_opt);
  REQUIRE_FALSE(config.vrp.enable_two_opt);
  REQUIRE_FALSE(config.trips.enable_two_opt);

  // Capacity 500 from the frozen data contract, checked against reference/config_legacy.json.
  REQUIRE(config.split.capacity == Approx(500.0).margin(1e-12));
  REQUIRE(config.split.mode == vrp::SplitMode::CapacityOnly);
}

TEST_CASE("the C++ configuration agrees with the extracted legacy settings") {
  const vrp::PipelineConfig config = vrp::io::load_run_config(config_dir() / "parity_code.json");
  const vrp::io::JsonValue legacy = vrp::io::parse_json(read_text(reference_dir() / "config_legacy.json"));
  const vrp::io::JsonValue stages = legacy.at("from_archived_code").at("stage_settings");

  struct Expectation {
    const char* stage;
    int population;
    double crossover;
    double ticket;
    double swap;
    double inversion;
  };

  const Expectation expectations[] = {
      {"tsp", 20, 0.5, 0.2, 0.0005, 0.07},
      {"vrp", 20, 0.6, 0.1, 0.001, 0.08},
      // Stage 3 never re-assigns p.population, so it inherits 20 from the stage-2 block (line 222).
      {"optimization", 20, 0.5, 0.2, 0.0005, 0.07},
  };
  const vrp::GaConfig ours[] = {config.tsp, config.vrp, config.trips};

  for (std::size_t i = 0; i < 3; ++i) {
    const vrp::io::JsonValue assignments = stages.at(expectations[i].stage).at("assignments");
    INFO(expectations[i].stage);

    // The extractor records every assignment with its source line, so each entry is a one-element
    // list of {value, line} objects.
    const auto value_of = [&assignments](const char* field) {
      const vrp::io::JsonValue entries = assignments.at(field);
      REQUIRE_FALSE(entries.items().empty());
      return entries.items().at(0).at("value").as_double();
    };

    if (std::string(expectations[i].stage) != "optimization") {
      REQUIRE(value_of("population") == Approx(expectations[i].population).margin(1e-12));
    }
    REQUIRE(value_of("crossoverRate") == Approx(expectations[i].crossover).margin(1e-12));
    REQUIRE(value_of("ticketRateInit") == Approx(expectations[i].ticket).margin(1e-12));
    REQUIRE(value_of("mutationProbSwapInit") == Approx(expectations[i].swap).margin(1e-12));
    REQUIRE(value_of("mutationProbInversion") == Approx(expectations[i].inversion).margin(1e-12));

    if (std::string(expectations[i].stage) != "optimization") {
      REQUIRE(ours[i].population_size == static_cast<int>(value_of("population")));
    }
    REQUIRE(ours[i].crossover_rate == Approx(value_of("crossoverRate")).margin(1e-12));
    REQUIRE(ours[i].ticket_rate == Approx(value_of("ticketRateInit")).margin(1e-12));
    REQUIRE(ours[i].swap_mutation_rate == Approx(value_of("mutationProbSwapInit")).margin(1e-12));
    REQUIRE(ours[i].inversion_mutation_rate == Approx(value_of("mutationProbInversion")).margin(1e-12));
  }

  // The archived driver's generation budgets (1000 / 100000 / 1000) and the deck's budgets
  // (250000 / 200000 / 5000) must both stay representable as configurations.
  const vrp::PipelineConfig deck = vrp::io::load_run_config(config_dir() / "parity_deck.json");
  REQUIRE(deck.tsp.generations == 250000);
  REQUIRE(deck.vrp.generations == 200000);
  REQUIRE(deck.trips.generations == 5000);

  // The inactive 2-opt branch of the archived stage 1 is recorded as its own configuration.
  const vrp::PipelineConfig two_opt = vrp::io::load_run_config(config_dir() / "parity_code_two_opt.json");
  REQUIRE(two_opt.tsp.enable_two_opt);
  REQUIRE(two_opt.tsp.population_size == 10);
  REQUIRE(two_opt.tsp.crossover_rate == Approx(0.8).margin(1e-12));
  REQUIRE(two_opt.tsp.ticket_rate == Approx(0.6).margin(1e-12));
  REQUIRE(two_opt.tsp.neighbours_to_check == 5);
  REQUIRE_FALSE(two_opt.tsp.enable_inversion_mutation);
}

TEST_CASE("a broken configuration is rejected instead of silently defaulted") {
  const auto expect_rejection = [](const std::string& text) {
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "vrp_bad_config.json";
    {
      std::ofstream out(path);
      out << text;
    }
    REQUIRE_THROWS_AS(vrp::io::load_run_config(path), std::exception);
  };

  expect_rejection(R"({"schema_version": 2, "stages": {}})");
  expect_rejection(R"({"schema_version": 1, "split": {"mode": "both"}})");
  expect_rejection(R"({"schema_version": 1, "stages": {"tsp": {"crossover_rate": 1.5}}})");
  expect_rejection(R"({"schema_version": 1, "stages": {"tsp": {"population_size": 1}}})");
  expect_rejection(R"({"schema_version": 1, "stages": {"vrp": {"init_mode": "Annealing"}}})");
  expect_rejection(R"({"schema_version": 1, "backend": "openmp"})");
  expect_rejection(R"({"schema_version": 1,,})");
}

TEST_CASE("the configuration round-trips through JSON") {
  const vrp::PipelineConfig config = vrp::io::load_run_config(config_dir() / "smoke.json");
  const std::string rendered = vrp::io::render_json(vrp::io::run_config_to_json(config));
  const vrp::io::JsonValue parsed = vrp::io::parse_json(rendered);

  REQUIRE(parsed.at("name").as_string() == "smoke");
  REQUIRE(parsed.at("stages").at("vrp").at("generations").as_int() == config.vrp.generations);
  REQUIRE(parsed.at("stages").at("vrp").at("crossover_rate").as_double() ==
          Approx(config.vrp.crossover_rate).margin(1e-12));
  REQUIRE(parsed.at("split").at("mode").as_string() == "capacity_only");
}

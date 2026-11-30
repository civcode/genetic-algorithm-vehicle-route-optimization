#include <catch2/catch_test_macros.hpp>

#include "vrp/core/instance.hpp"
#include "vrp/core/version.hpp"

TEST_CASE("version and toolchain report are populated") {
  REQUIRE_FALSE(vrp::project_version().empty());
  REQUIRE(vrp::toolchain_report(false).find("compiler") != std::string::npos);
  REQUIRE(vrp::toolchain_report(true).find("tbb=on") != std::string::npos);
  REQUIRE(vrp::toolchain_report(false).find("tbb=off") != std::string::npos);
}

TEST_CASE("validate_instance rejects broken instances") {
  vrp::Instance inst;
  inst.node_count = 2;
  inst.capacity = 500;
  inst.coords = {{1829, 2757}, {1233, 253}};
  inst.demand = {0.0, 35.0};
  std::string error;
  REQUIRE(vrp::validate_instance(inst, error));

  inst.demand[0] = 5.0;
  REQUIRE_FALSE(vrp::validate_instance(inst, error));
  REQUIRE(error.find("depot") != std::string::npos);

  inst.demand[0] = 0.0;
  inst.capacity = 10;
  REQUIRE_FALSE(vrp::validate_instance(inst, error));
  REQUIRE(error.find("capacity") != std::string::npos);
}

TEST_CASE("implied minimum vehicles rounds up") {
  vrp::Instance inst;
  inst.node_count = 2;
  inst.capacity = 500;
  inst.coords = {{0, 0}, {1, 1}};
  inst.demand = {0.0, 3200.0};
  REQUIRE(vrp::implied_minimum_vehicles(inst) == 7);
}

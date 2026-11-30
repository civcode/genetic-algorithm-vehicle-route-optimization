#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "vrp/core/limits.hpp"

TEST_CASE("operating_hours follows the legacy k1/k2 hypothesis") {
  const vrp::TimeModel model{0.001, 0.01};
  REQUIRE(vrp::operating_hours(10000.0, 25, model) == Catch::Approx(10.25).margin(1e-12));  // 10000*0.001 + 25*0.01
  REQUIRE(vrp::operating_hours(0.0, 0, model) == 0.0);
}

TEST_CASE("cost limits are opt-in and report the violated bound") {
  vrp::Route route;
  route.nodes = {0, 1, 2, 0};
  route.length_px = 12000.0;

  vrp::CostLimits limits;
  REQUIRE(vrp::limit_violation(route, limits, {0.001, 0.01}).empty());

  limits.enforce_distance = true;
  limits.max_route_length_px = 10000.0;
  REQUIRE(vrp::limit_violation(route, limits, {0.001, 0.01}).find("length") != std::string::npos);

  limits.enforce_distance = false;
  limits.enforce_time = true;
  limits.max_operating_hours = 5.0;   // 12 h + 3 stops -> violated
  REQUIRE(vrp::limit_violation(route, limits, {0.001, 0.01}).find("time") != std::string::npos);
}

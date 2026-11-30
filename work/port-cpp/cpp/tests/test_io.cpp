#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <stdexcept>

#include "test_data_dir.hpp"
#include "vrp/core/instance.hpp"
#include "vrp/io/csv.hpp"

TEST_CASE("frozen instance contract loads with the audited values") {
  const auto dir = vrp_test::data_dir();
  const vrp::Instance inst = vrp::io::load_instance_dir(dir);

  REQUIRE(inst.node_count == 189);
  REQUIRE(inst.coords.size() == 189);
  REQUIRE(inst.coords[0].row_px == 1829.0);   // depot, image row
  REQUIRE(inst.coords[0].col_px == 2757.0);   // depot, image column

  double sum = 0.0;
  for (int i = 1; i < inst.node_count; ++i) sum += inst.demand[i];
  REQUIRE(sum == 3200.0);

  REQUIRE(inst.capacity == 500);

  std::string error;
  REQUIRE(vrp::validate_instance(inst, error));
}

TEST_CASE("missing data files are reported, not ignored") {
  const auto dir = vrp_test::data_dir();
  REQUIRE_THROWS_AS(vrp::io::load_instance_csv(dir / "does-not-exist.csv"), std::runtime_error);
}

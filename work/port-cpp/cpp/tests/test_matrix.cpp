#include <catch2/catch_test_macros.hpp>

#include "test_data_dir.hpp"
#include "vrp/io/csv.hpp"

TEST_CASE("frozen distance matrix matches the archive audit") {
  const auto dir = vrp_test::data_dir();
  const vrp::DistanceMatrix matrix = vrp::io::load_distance_matrix_csv(dir / "distance_matrix.csv");

  REQUIRE(matrix.size() == 189);
  double worst = -1.0;
  REQUIRE(matrix.asymmetries(&worst) == 0);
  REQUIRE(worst == 0.0);
  for (vrp::NodeId i = 0; i < 189; ++i) REQUIRE(matrix.at(i, i) == 0.0);

  double min_d = 1e9;
  double max_d = 0.0;
  for (vrp::NodeId i = 0; i < 189; ++i) {
    for (vrp::NodeId j = i + 1; j < 189; ++j) {
      const double d = matrix.at(i, j);
      REQUIRE(d > 0.0);
      min_d = d < min_d ? d : min_d;
      max_d = d > max_d ? d : max_d;
    }
  }
  REQUIRE(min_d == 15.0);
  REQUIRE(max_d == 3661.0);
}

TEST_CASE("matrix access is bounds checked") {
  const vrp::DistanceMatrix matrix(3);
  REQUIRE_THROWS_AS(matrix.at(3, 0), std::out_of_range);
  REQUIRE_THROWS_AS(matrix.at(0, -1), std::out_of_range);
}

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

#include "vrp/io/csv.hpp"

namespace {

std::filesystem::path scratch(const std::string& name, const std::string& body) {
  const auto path = std::filesystem::temp_directory_path() / ("vrp_test_" + name);
  std::ofstream out(path);
  out << body;
  out.close();
  return path;
}

}  // namespace

TEST_CASE("loaders assert the frozen schema instead of guessing") {
  const auto bad_header = scratch("bad_header.csv", "index,row,col\n0,1,2\n");
  REQUIRE_THROWS_AS(vrp::io::load_instance_csv(bad_header), std::runtime_error);

  const auto bad_order = scratch("bad_order.csv", "id,role,row_px,col_px,demand\n1,store,1,1,5\n0,depot,0,0,0\n");
  REQUIRE_THROWS_AS(vrp::io::load_instance_csv(bad_order), std::runtime_error);

  const auto no_depot = scratch("no_depot.csv", "id,role,row_px,col_px,demand\n0,store,1,1,5\n1,store,2,2,5\n");
  REQUIRE_THROWS_AS(vrp::io::load_instance_csv(no_depot), std::runtime_error);

  const auto short_row = scratch("short_row.csv", "id,role,row_px,col_px,demand\n0,depot,1,1\n");
  REQUIRE_THROWS_AS(vrp::io::load_instance_csv(short_row), std::runtime_error);

  const auto self_loop = scratch("self_loop.csv", "u,v,length_px\n1,1,0.0\n");
  REQUIRE_THROWS_AS(vrp::io::load_road_edges_csv(self_loop), std::runtime_error);

  const auto ragged = scratch("ragged.csv", ",0,1\n0,1\n");
  REQUIRE_THROWS_AS(vrp::io::load_distance_matrix_csv(ragged), std::runtime_error);
}

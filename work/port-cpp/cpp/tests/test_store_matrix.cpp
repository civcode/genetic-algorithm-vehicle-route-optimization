#include <cmath>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "test_data_dir.hpp"
#include "vrp/graph/road_graph.hpp"
#include "vrp/io/csv.hpp"

TEST_CASE("store matrix rebuilt from the skeleton matches the archived matrix") {
  const auto dir = vrp_test::data_dir();
  const auto nodes = vrp::io::load_road_nodes_csv(dir / "road_nodes.csv");
  const auto edges = vrp::io::load_road_edges_csv(dir / "road_edges.csv");
  const auto mapping = vrp::io::load_store_to_node_csv(dir / "store_to_node.csv");
  const vrp::RoadGraph graph = vrp::build_road_graph(nodes, edges);

  const vrp::DistanceMatrix rebuilt = vrp::store_matrix_from_graph(graph, mapping);
  const vrp::DistanceMatrix stored = vrp::io::load_distance_matrix_csv(dir / "distance_matrix.csv");

  REQUIRE(rebuilt.size() == 189);
  for (vrp::NodeId i = 0; i < 189; ++i) REQUIRE(rebuilt.at(i, i) == 0.0);
  // Dijkstra is run once per source, so a rebuilt matrix can differ between d(a,b) and d(b,a) in
  // the last ulps. The port keeps that raw matrix (no silent symmetrisation) and the gate tolerances
  // cover it; the asymmetry must stay far below the legacy uint16 rounding.
  double asymmetry = 0.0;
  const std::size_t asymmetric_pairs = rebuilt.asymmetries(&asymmetry);
  INFO("asymmetric pairs: " << asymmetric_pairs << ", worst delta: " << asymmetry << " px");
  REQUIRE(asymmetry < 1e-9);

  double worst = 0.0;
  for (vrp::NodeId i = 0; i < 189; ++i) {
    for (vrp::NodeId j = i + 1; j < 189; ++j) {
      worst = std::max(worst, std::fabs(rebuilt.at(i, j) - stored.at(i, j)));
    }
  }
  REQUIRE(worst <= 1.0);   // archived matrix was uint16
}

TEST_CASE("road edge referencing an unknown node is rejected") {
  std::vector<vrp::RoadNode> nodes = {{1, {0.0, 0.0}}, {2, {3.0, 4.0}}};
  std::vector<vrp::RoadEdge> edges = {{1, 5, 10.0}};
  REQUIRE_THROWS_AS(vrp::build_road_graph(nodes, edges), std::out_of_range);
}

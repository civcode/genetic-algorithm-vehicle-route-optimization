#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

#include "test_data_dir.hpp"
#include "vrp/graph/road_graph.hpp"
#include "vrp/io/csv.hpp"
#include "vrp/pipeline/parity.hpp"

namespace {

struct Loaded {
  vrp::RoadGraph graph;
  std::vector<vrp::RoadNodeId> mapping;
  double csv_deviation = 0.0;
};

Loaded load_graph() {
  const auto dir = vrp_test::data_dir();
  const auto nodes = vrp::io::load_road_nodes_csv(dir / "road_nodes.csv");
  const auto edges = vrp::io::load_road_edges_csv(dir / "road_edges.csv");
  Loaded loaded;
  loaded.mapping = vrp::io::load_store_to_node_csv(dir / "store_to_node.csv");
  loaded.graph = vrp::build_road_graph(nodes, edges, &loaded.csv_deviation);
  return loaded;
}

}  // namespace

TEST_CASE("road skeleton loads with the audited sizes") {
  const Loaded loaded = load_graph();
  REQUIRE(loaded.graph.node_count() == 2852);
  REQUIRE(loaded.graph.edge_count() == 3081);
  REQUIRE(loaded.mapping.size() == 189);
  REQUIRE(loaded.mapping[0] == 2437);           // depot skeleton node
  REQUIRE(loaded.csv_deviation < 1e-6);         // CSV text matches recomputed hypot
}

TEST_CASE("V1: Dijkstra reproduces the legacy optPathData tree") {
  const Loaded loaded = load_graph();
  const auto reference = vrp::io::load_optpath_reference(
      (vrp_test::data_dir().parent_path() / "reference" / "optpath_min_length.csv"),
      (vrp_test::data_dir().parent_path() / "reference" / "optpath_predecessors.csv"));
  const auto tree = vrp::dijkstra_tree(loaded.graph, loaded.mapping[0]);

  REQUIRE(reference.distance_px.size() == 2852);
  double worst = 0.0;
  int unreachable = 0;
  int agreements = 0;
  int compared = 0;
  for (std::size_t i = 0; i < reference.distance_px.size(); ++i) {
    if (reference.distance_px[i] < 0.0) {
      ++unreachable;
      REQUIRE(tree.distance_px[i] < 0.0);
      continue;
    }
    ++compared;
    worst = std::max(worst, std::fabs(tree.distance_px[i] - reference.distance_px[i]));
    if (tree.predecessor[i] == reference.predecessor[i]) ++agreements;
  }
  REQUIRE(unreachable == 39);
  REQUIRE(worst < 1e-6);
  REQUIRE(agreements == compared);
}

TEST_CASE("V2 example: depot to store 1 is 2964.728887 px") {
  const Loaded loaded = load_graph();
  const auto tree = vrp::dijkstra_tree(loaded.graph, loaded.mapping[0]);
  const vrp::RoadNodeId store1_node = loaded.mapping[1];
  REQUIRE(store1_node == 82);
  REQUIRE(tree.distance_px[static_cast<std::size_t>(store1_node) - 1] == Catch::Approx(2964.728887).margin(1e-6));

  const auto path = vrp::reconstruct_path(tree, store1_node);
  REQUIRE_FALSE(path.empty());
  REQUIRE(path.front() == loaded.mapping[0]);
  REQUIRE(path.back() == store1_node);
  REQUIRE(path.size() > 2);
}

TEST_CASE("graph parity report is green against the frozen reference") {
  const Loaded loaded = load_graph();
  const auto reference = vrp::io::load_optpath_reference(
      (vrp_test::data_dir().parent_path() / "reference" / "optpath_min_length.csv"),
      (vrp_test::data_dir().parent_path() / "reference" / "optpath_predecessors.csv"));
  const auto tree = vrp::dijkstra_tree(loaded.graph, loaded.mapping[0]);
  const vrp::DistanceMatrix rebuilt = vrp::store_matrix_from_graph(loaded.graph, loaded.mapping);
  const vrp::DistanceMatrix stored = vrp::io::load_distance_matrix_csv(vrp_test::data_dir() / "distance_matrix.csv");

  const vrp::GraphParity parity = vrp::compare_with_reference(tree, reference, rebuilt, stored);
  REQUIRE(parity.unreachable_reference == 39);
  REQUIRE(parity.unreachable_rebuilt == 39);
  REQUIRE(parity.max_tree_diff_px < 1e-6);
  REQUIRE(parity.predecessor_agreement == 1.0);
  REQUIRE(parity.max_matrix_diff_px <= 1.0);
  REQUIRE(parity.share_within_1px == 1.0);
  REQUIRE(parity.ok);
  REQUIRE(vrp::render_parity(parity).find("OK") != std::string::npos);
}

#include <cxxopts.hpp>

#include <filesystem>
#include <iostream>
#include <string>

#include "vrp/core/instance.hpp"
#include "vrp/core/version.hpp"
#include "vrp/io/csv.hpp"
#include "vrp/graph/road_graph.hpp"
#include "vrp/graph/tour.hpp"
#include "vrp/parallel/execution.hpp"
#include "vrp/pipeline/parity.hpp"
#include "vrp/vrp/split.hpp"
#include "vrp/pipeline/report.hpp"

int main(int argc, char** argv) {
  cxxopts::Options options("vrp-cli",
                           "Genetic vehicle-route optimiser (C++ reimplementation of the legacy "
                           "7-Eleven MATLAB solver)");
  options.add_options()
      ("h,help", "show usage")
      ("version", "print version and toolchain")
      ("command", "version | info | verify-graph | verify-split | run (default info)", cxxopts::value<std::string>())
      ("data", "data contract directory (default $VRP_DATA_DIR)", cxxopts::value<std::string>()->default_value(""))
      ("config", "run configuration file (enabled in milestone M5)", cxxopts::value<std::string>()->default_value(""))
      ("reference", "reference directory (default $VRP_REFERENCE_DIR)", cxxopts::value<std::string>()->default_value(""))
      ("instance", "instance name for verify-split (711 or a benchmark name)", cxxopts::value<std::string>()->default_value("711"));

  options.parse_positional({"command"});
  auto args = options.parse(argc, argv);
  if (args.count("help") != 0) {
    std::cout << options.help() << '\n';
    return 0;
  }

  const std::string command = args.count("command") != 0 ? args["command"].as<std::string>() : "info";
  if (args.count("version") != 0 || command == "version") {
    std::cout << "vrp-cli " << vrp::project_version() << '\n' << vrp::toolchain_report(vrp::tbb_backend_available()) << '\n';
    return 0;
  }

  if (command == "verify-graph") {
    const std::filesystem::path data = vrp::io::resolve_data_dir(args["data"].as<std::string>());
    const std::filesystem::path reference_dir = vrp::io::resolve_reference_dir(args["reference"].as<std::string>());
    const auto nodes = vrp::io::load_road_nodes_csv(data / "road_nodes.csv");
    const auto edges = vrp::io::load_road_edges_csv(data / "road_edges.csv");
    const auto mapping = vrp::io::load_store_to_node_csv(data / "store_to_node.csv");
    double deviation = 0.0;
    const vrp::RoadGraph graph = vrp::build_road_graph(nodes, edges, &deviation);
    const vrp::ShortestPathTree tree = vrp::dijkstra_tree(graph, mapping[0]);
    const vrp::io::OptPathReference reference = vrp::io::load_optpath_reference(
        reference_dir / "optpath_min_length.csv", reference_dir / "optpath_predecessors.csv");
    const vrp::DistanceMatrix rebuilt = vrp::store_matrix_from_graph(graph, mapping);
    const vrp::DistanceMatrix stored = vrp::io::load_distance_matrix_csv(data / "distance_matrix.csv");

    vrp::GraphParity parity = vrp::compare_with_reference(tree, reference, rebuilt, stored);
    parity.edge_weight_csv_deviation_px = deviation;
    std::cout << "vrp-cli verify-graph (gates V1 + V2)\n"
              << "  graph             : " << graph.node_count() << " nodes, " << graph.edge_count()
              << " undirected edges, source node " << mapping[0] << "\n"
              << vrp::render_parity(parity) << "\n";
    return parity.ok ? 0 : 1;
  }

  if (command == "verify-split") {
    const std::filesystem::path data = vrp::io::resolve_data_dir(args["data"].as<std::string>());
    const std::filesystem::path reference_dir = vrp::io::resolve_reference_dir(args["reference"].as<std::string>());
    const std::string name = args["instance"].as<std::string>();

    vrp::Instance instance;
    vrp::DistanceMatrix dist;
    if (name == "711") {
      instance = vrp::io::load_instance_csv(data / "instance.csv");
      instance.capacity = vrp::io::read_json_int(data / "instance_meta.json", "capacity", 0);
      dist = vrp::io::load_distance_matrix_csv(data / "distance_matrix.csv");
    } else {
      const std::filesystem::path dir = data / "benchmarks";
      instance = vrp::io::load_instance_csv(dir / (name + ".instance.csv"));
      instance.capacity = vrp::io::read_json_int(dir / (name + ".meta.json"), "capacity", 0);
      dist = vrp::io::load_distance_matrix_csv(dir / (name + ".matrix.csv"));
    }

    std::vector<vrp::io::SplitGoldenRow> selected;
    for (const auto& row : vrp::io::load_split_golden(reference_dir / "split_golden.csv")) {
      if (row.instance == name) selected.push_back(row);
    }
    if (selected.empty()) {
      std::cerr << "no golden split rows for instance '" << name << "'\n";
      return 2;
    }

    const vrp::SplitParity parity = vrp::compare_split_with_golden(selected, instance, dist);
    std::cout << "vrp-cli verify-split (gate V4, instance " << name << ")\n" << vrp::render_split_parity(parity) << "\n";
    return parity.ok ? 0 : 1;
  }

  if (command == "run") {
    std::cerr << "vrp-cli run is enabled in milestone M5 (sequential pipeline, gate V7)\n";
    return 3;
  }
  if (command != "info") {
    std::cerr << "unknown command: " << command << '\n' << options.help();
    return 2;
  }

  const std::filesystem::path dir = vrp::io::resolve_data_dir(args["data"].as<std::string>());
  const vrp::Instance inst = vrp::io::load_instance_dir(dir);
  const vrp::DistanceMatrix dist = vrp::io::load_distance_matrix_csv(dir / "distance_matrix.csv");

  std::string error;
  if (!vrp::validate_instance(inst, error)) {
    std::cerr << "instance validation failed: " << error << '\n';
    return 1;
  }

  vrp::PipelineReport report = vrp::summarize(inst, dist);
  report.data_dir = dir.string();
  std::cout << vrp::render_report(report) << '\n';
  return 0;
}

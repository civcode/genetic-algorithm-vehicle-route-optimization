#include <cxxopts.hpp>

#include <filesystem>
#include <iostream>
#include <string>

#include "vrp/core/instance.hpp"
#include "vrp/core/version.hpp"
#include "vrp/io/csv.hpp"
#include "vrp/parallel/execution.hpp"
#include "vrp/pipeline/report.hpp"

int main(int argc, char** argv) {
  cxxopts::Options options("vrp-cli",
                           "Genetic vehicle-route optimiser (C++ reimplementation of the legacy "
                           "7-Eleven MATLAB solver)");
  options.add_options()
      ("h,help", "show usage")
      ("version", "print version and toolchain")
      ("command", "version | info | run (default info)", cxxopts::value<std::string>())
      ("data", "data contract directory (default $VRP_DATA_DIR)", cxxopts::value<std::string>()->default_value(""))
      ("config", "run configuration file (enabled in milestone M5)", cxxopts::value<std::string>()->default_value(""));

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

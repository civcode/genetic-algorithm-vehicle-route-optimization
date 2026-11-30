#include <cxxopts.hpp>

#include <cstdint>
#include <filesystem>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>

#include "vrp/core/instance.hpp"
#include "vrp/core/version.hpp"
#include "vrp/graph/road_graph.hpp"
#include "vrp/graph/tour.hpp"
#include "vrp/io/config.hpp"
#include "vrp/io/csv.hpp"
#include "vrp/io/results.hpp"
#include "vrp/parallel/execution.hpp"
#include "vrp/pipeline/parity.hpp"
#include "vrp/pipeline/pipeline.hpp"
#include "vrp/pipeline/sweep.hpp"
#include "vrp/pipeline/report.hpp"
#include "vrp/vrp/split.hpp"

namespace {

// Configuration files live with the project, not in the data contract directory, so the resolution
// order is: explicit option, $VRP_CONFIG_FILE, then the usual build-time working directories.
std::filesystem::path resolve_config_path(const std::string& option) {
  if (!option.empty()) {
    if (!std::filesystem::exists(option)) throw std::runtime_error("config file not found: " + option);
    return option;
  }
  if (const char* env = std::getenv("VRP_CONFIG_FILE"); env != nullptr && *env != '\0') {
    if (!std::filesystem::exists(env)) throw std::runtime_error("VRP_CONFIG_FILE not found: " + std::string(env));
    return env;
  }
  for (const char* candidate : {"config/parity_code.json", "../config/parity_code.json",
                                "/work/config/parity_code.json"}) {
    if (std::filesystem::exists(candidate)) return candidate;
  }
  throw std::runtime_error("no run configuration found; pass --config <file>");
}

std::filesystem::path resolve_out_dir(const std::string& option) {
  if (!option.empty()) return option;
  if (const char* env = std::getenv("VRP_OUT_DIR"); env != nullptr && *env != '\0') return env;
  return "results";
}

vrp::ExecutionPolicy resolve_backend(const std::string& name) {
  if (name == "sequential") return vrp::ExecutionPolicy::Sequential;
  if (name == "tbb") {
    if (!vrp::tbb_backend_available()) throw std::runtime_error("--backend tbb requires a -DVRP_ENABLE_TBB=ON build");
    return vrp::ExecutionPolicy::Tbb;
  }
  throw std::runtime_error("--backend must be sequential or tbb (got '" + name + "')");
}

}  // namespace

int main(int argc, char** argv) {
  cxxopts::Options options("vrp-cli",
                          "Genetic vehicle-route optimiser (C++ reimplementation of the legacy "
                          "7-Eleven MATLAB solver)");
  options.add_options()
      ("h,help", "show usage")
      ("version", "print version and toolchain")
      ("command",
       "version | info | check | verify-graph | verify-split | tsp | vrp | trips | run | sweep (default info)",
       cxxopts::value<std::string>())
      ("data", "data contract directory (default $VRP_DATA_DIR)", cxxopts::value<std::string>()->default_value(""))
      ("reference", "reference directory (default $VRP_REFERENCE_DIR)", cxxopts::value<std::string>()->default_value(""))
      ("config", "run configuration JSON (default $VRP_CONFIG_FILE or config/parity_code.json)",
       cxxopts::value<std::string>()->default_value(""))
      ("out", "artifact output directory for run/tsp/vrp (default $VRP_OUT_DIR or ./results)",
       cxxopts::value<std::string>()->default_value(""))
      ("instance", "instance name: 711 or a benchmark name (overrides the config)",
       cxxopts::value<std::string>()->default_value(""))
      ("seed", "override the configuration seed", cxxopts::value<std::uint64_t>())
      ("backend", "sequential | tbb (overrides the configuration)", cxxopts::value<std::string>())
      ("threads", "worker threads for parallel backends (0 = backend default)",
       cxxopts::value<int>()->default_value("0"))
      ("seeds", "sweep: how many seeds to run (seed, seed + 1, ...)", cxxopts::value<int>()->default_value("1"))
      ("parallel-seeds", "sweep: run this many seeds concurrently (needs a -DVRP_ENABLE_TBB=ON build)",
       cxxopts::value<int>()->default_value("0"))
      ("generations", "override the generation budget of every stage (diagnostics, not parity runs)",
       cxxopts::value<int>())
      ("init", "stage initialisation mode: RandomPermutation | NearestNeighbour | Seeded (diagnostics)",
       cxxopts::value<std::string>())
      ("two-opt", "on | off, overrides the per-stage 2-opt switches (diagnostics)", cxxopts::value<std::string>())
      ("no-write", "run without writing run.json / solution.json / solution.csv")
      ("verbose", "print the per-generation history");

  options.parse_positional({"command"});
  auto args = options.parse(argc, argv);
  if (args.count("help") != 0) {
    std::cout << options.help() << '\n';
    return 0;
  }

  const std::string command = args.count("command") != 0 ? args["command"].as<std::string>() : "info";
  if (args.count("version") != 0 || command == "version") {
    std::cout << "vrp-cli " << vrp::project_version() << '\n'
              << vrp::toolchain_report(vrp::tbb_backend_available()) << '\n';
    return 0;
  }

  try {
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

      const vrp::io::LoadedInstance loaded = vrp::io::load_instance_by_name(name);
      const vrp::DistanceMatrix dist =
          name == "711"
              ? vrp::io::load_distance_matrix_csv(vrp::io::resolve_data_dir(args["data"].as<std::string>()) / "distance_matrix.csv")
              : vrp::io::load_distance_matrix_csv(vrp::io::resolve_data_dir(args["data"].as<std::string>()) / "benchmarks" /
                                                  (name + ".matrix.csv"));

      std::vector<vrp::io::SplitGoldenRow> selected;
      for (const auto& row : vrp::io::load_split_golden(reference_dir / "split_golden.csv")) {
        if (row.instance == name) selected.push_back(row);
      }
      if (selected.empty()) {
        std::cerr << "no golden split rows for instance '" << name << "'\n";
        return 2;
      }

      const vrp::SplitParity parity = vrp::compare_split_with_golden(selected, loaded.instance, dist);
      std::cout << "vrp-cli verify-split (gate V4, instance " << name << ")\n"
                << vrp::render_split_parity(parity) << "\n";
      return parity.ok ? 0 : 1;
    }

    if (command == "info") {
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

    // Anything below needs a run configuration.
    const std::filesystem::path config_path = resolve_config_path(args["config"].as<std::string>());
    vrp::PipelineConfig config = vrp::io::load_run_config(config_path);

    if (!args["instance"].as<std::string>().empty()) config.instance = args["instance"].as<std::string>();
    if (args.count("seed") != 0) config.seed = args["seed"].as<std::uint64_t>();
    if (args.count("generations") != 0) {
      config.tsp.generations = args["generations"].as<int>();
      config.vrp.generations = args["generations"].as<int>();
      config.trips.generations = args["generations"].as<int>();
    }
    if (args.count("init") != 0) {
      const std::string mode = args["init"].as<std::string>();
      config.tsp.init_mode = mode;
      config.trips.init_mode = mode;
      if (mode != "RandomPermutation") config.vrp.init_mode = mode;   // the VRP stage stays TSP-seeded by design
    }
    if (args.count("two-opt") != 0) {
      const std::string value = args["two-opt"].as<std::string>();
      if (value != "on" && value != "off") throw std::runtime_error("--two-opt must be on or off");
      const bool enabled = value == "on";
      config.tsp.enable_two_opt = enabled;
      config.vrp.enable_two_opt = enabled;
      config.trips.enable_two_opt = enabled;
    }
    const std::string backend = args.count("backend") != 0 ? args["backend"].as<std::string>() : config.backend;
    config.backend = backend;
    config.threads = args["threads"].as<int>();

    if (command == "check") {
      // Fast pre-run gate: graph parity (V1/V2) plus splitting parity (V4) for the configured instance.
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

      const vrp::io::LoadedInstance loaded = vrp::io::load_instance_by_name(config.instance);
      std::vector<vrp::io::SplitGoldenRow> selected;
      for (const auto& row : vrp::io::load_split_golden(reference_dir / "split_golden.csv")) {
        if (row.instance == config.instance) selected.push_back(row);
      }
      const vrp::SplitParity split_parity =
          selected.empty() ? vrp::SplitParity{} : vrp::compare_split_with_golden(selected, loaded.instance, stored);

      std::cout << "vrp-cli check (gates V1 + V2 + V4, instance " << config.instance << ")\n"
                << vrp::render_parity(parity) << vrp::render_split_parity(split_parity) << "\n";
      return (parity.ok && (selected.empty() || split_parity.ok)) ? 0 : 1;
    }

    // tsp = stage 1, vrp = stages 1-2, trips/run = the full three-stage pipeline. Stage 3 optimises the
    // trips produced by stage 2, so `trips` necessarily runs the earlier stages first.
    int last_stage = 3;
    if (command == "tsp") last_stage = 1;
    else if (command == "vrp") last_stage = 2;
    else if (command == "run" || command == "trips" || command == "sweep") last_stage = 3;
    else {
      std::cerr << "unknown command: " << command << '\n' << options.help();
      return 2;
    }

    const vrp::io::LoadedInstance loaded = vrp::io::load_instance_by_name(config.instance);
    const vrp::Instance instance = loaded.instance;
    const vrp::DistanceMatrix dist =
        config.instance == "711"
            ? vrp::io::load_distance_matrix_csv(vrp::io::resolve_data_dir(args["data"].as<std::string>()) / "distance_matrix.csv")
            : vrp::io::load_distance_matrix_csv(vrp::io::resolve_data_dir(args["data"].as<std::string>()) / "benchmarks" /
                                                (config.instance + ".matrix.csv"));

    std::string error;
    if (!vrp::validate_instance(instance, error)) {
      std::cerr << "instance validation failed: " << error << '\n';
      return 1;
    }

    if (command == "sweep") {
      vrp::SweepRequest request;
      request.base = config;
      request.seed_base = config.seed;
      request.seeds = args["seeds"].as<int>();
      request.parallel_seeds = args["parallel-seeds"].as<int>();
      request.last_stage = last_stage;

      if (request.parallel_seeds > 1 && !vrp::tbb_backend_available()) {
        throw std::runtime_error("--parallel-seeds > 1 requires a -DVRP_ENABLE_TBB=ON build");
      }

      const auto started = std::chrono::steady_clock::now();
      const std::vector<vrp::SweepRun> runs = vrp::run_sweep(instance, dist, request);
      const double wall_ms =
          std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
      std::cout << vrp::describe_sweep(runs, request, wall_ms);

      if (args.count("no-write") == 0) {
        const vrp::io::RunProvenance provenance = vrp::io::make_provenance(config_path, loaded.data_files);
        const std::filesystem::path root = resolve_out_dir(args["out"].as<std::string>());
        const std::string stem = config_path.stem().string() + "-" + config.instance;
        for (const vrp::SweepRun& run : runs) {
          vrp::io::write_results(root / (stem + "-" + std::to_string(run.seed)), run.result, provenance, instance,
                                 dist, config.instance);
        }
        const std::filesystem::path summary =
            vrp::write_sweep_summary(root / (stem + "-sweep"), runs, request, wall_ms, config_path.string());
        std::cout << "  artifacts         : " << summary.string() << " plus " << runs.size()
                  << " per-seed bundles under " << (root / stem).string() << "-<seed>/\n";
      }
      return 0;
    }

    const vrp::PipelineResult result = vrp::run_pipeline(instance, dist, config, resolve_backend(backend), last_stage);
    std::cout << vrp::describe_pipeline(result);

    if (args.count("verbose") != 0) {
      for (const vrp::StageReport& stage : result.stages) {
        std::cout << "  generation history, stage " << stage.name << ":\n";
        for (const vrp::GenerationRecord& record : stage.history) {
          std::cout << "    gen " << record.generation << " best " << record.best_px << " mean " << record.mean_px
                    << " worst " << record.worst_px << '\n';
        }
      }
    }

    if (args.count("no-write") == 0) {
      const vrp::io::RunProvenance provenance = vrp::io::make_provenance(config_path, loaded.data_files);
      const std::filesystem::path out_dir = resolve_out_dir(args["out"].as<std::string>());
      const auto written = vrp::io::write_results(out_dir, result, provenance, instance, dist, config.instance);
      std::cout << "  artifacts         :";
      for (const auto& path : written) std::cout << ' ' << path.string();
      std::cout << '\n';
    }

    std::cout << "\n  config            : " << config_path.string() << '\n'
              << "  stage settings    : tsp " << config.tsp.generations << " / vrp " << config.vrp.generations
              << " / trips " << config.trips.generations << " generations\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "vrp-cli " << command << " failed: " << error.what() << '\n';
    return 1;
  }
}

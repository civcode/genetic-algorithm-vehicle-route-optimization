#include "vrp/pipeline/pipeline.hpp"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <stdexcept>

#include "vrp/core/instance.hpp"
#include "vrp/genetic/operators.hpp"
#include "vrp/graph/tour.hpp"
#include "vrp/graph/two_opt.hpp"

namespace vrp {
namespace {

std::vector<NodeId> all_stores(const Instance& inst) {
  std::vector<NodeId> stores;
  stores.reserve(static_cast<std::size_t>(inst.node_count - 1));
  for (int i = 1; i < inst.node_count; ++i) stores.push_back(i);
  return stores;
}

std::vector<GenerationRecord> subsample(const std::vector<GenerationRecord>& history, int stride) {
  if (stride <= 1 || history.empty()) return history;
  std::vector<GenerationRecord> out;
  out.reserve(history.size() / static_cast<std::size_t>(stride) + 2);
  for (std::size_t i = 0; i + 1 < history.size(); i += static_cast<std::size_t>(stride)) out.push_back(history[i]);
  out.push_back(history.back());
  return out;
}

StageReport make_stage_report(const std::string& name, const GaConfig& config, const GaResult& result,
                              int stride) {
  StageReport report;
  report.name = name;
  report.population_size = config.population_size;
  report.generations = config.generations;
  report.evaluations = result.evaluations;
  report.wall_ms = result.wall_ms;
  report.best_px = result.best_cost_px;
  report.history = subsample(result.history, stride);
  report.init_mode = config.init_mode;
  report.two_opt_enabled = config.enable_two_opt;
  return report;
}

}  // namespace

PipelineResult run_pipeline(const Instance& inst, const DistanceMatrix& dist, const PipelineConfig& config,
                            ExecutionPolicy policy, int last_stage) {
  if (last_stage < 1 || last_stage > 3) throw std::invalid_argument("last_stage must be 1, 2 or 3");
  std::string error;
  if (!validate_instance(inst, error)) throw std::invalid_argument("invalid instance: " + error);
  if (!validate_ga_config(config.tsp, error)) throw std::invalid_argument("invalid tsp stage: " + error);
  if (!validate_ga_config(config.vrp, error)) throw std::invalid_argument("invalid vrp stage: " + error);
  if (!validate_ga_config(config.trips, error)) throw std::invalid_argument("invalid trips stage: " + error);

  const auto started = std::chrono::steady_clock::now();
  PipelineResult result;
  result.seed = config.seed;
  result.config = config;
  // The thread budget is applied before the backend is described, so run.json records the budget the run
  // actually ran with, which is what the gate V8 determinism matrix depends on.
  set_thread_budget(static_cast<std::size_t>(config.threads > 0 ? config.threads : 0));
  const BackendInfo info = backend_info(policy);
  result.backend = info.name;
  result.threads = config.threads > 0 ? config.threads : static_cast<int>(info.threads);

  GaResult tsp_stage;

  const std::vector<NodeId> stores = all_stores(inst);
  const bool need_two_opt = config.tsp.enable_two_opt || config.vrp.enable_two_opt || config.trips.enable_two_opt;
  const bool need_nearest = need_two_opt || config.tsp.init_mode == "NearestNeighbour" ||
                            config.trips.init_mode == "NearestNeighbour";
  const NeighbourIndex neighbours = need_nearest ? build_neighbour_index(dist) : NeighbourIndex{};

  // PopulationInitMode 'NearestNeighbour' (the archived stage-1 mode, xMain_tests_711.m line 122) walks
  // the store set greedily from a different start store per individual. The archived variant walked the
  // full city set including the depot; the port walks stores only because the port brackets tours with
  // the depot implicitly (documented deviation, docs/SESSION_NOTES.md).
  const auto nearest_population = [&](const std::vector<NodeId>& list, const GaConfig& stage_config) {
    const int size = static_cast<int>(list.size());
    Population population(stage_config.population_size, size);
    for (int i = 0; i < stage_config.population_size; ++i) {
      population.set_order(i, nearest_neighbour_tour(list, i % size, neighbours.node));
    }
    return population;
  };

  const auto two_opt_improve = [&](const std::vector<NodeId>& order, double length) {
    if (!need_two_opt) return order;
    const TwoOptResult improved =
        two_opt_search(order, length, dist, neighbours, config.tsp.neighbours_to_check);
    return improved.tour;
  };

  // ------------------------------------------------------------------ stage 1: TSP
  {
    const OrderCost cost = [&](const std::vector<NodeId>& order) { return path_length_px(dist, order); };
    const LocalImprove improve = [&](const std::vector<NodeId>& order, double length) {
      return config.tsp.enable_two_opt ? two_opt_improve(order, length) : order;
    };
    const Population initial =
        config.tsp.init_mode == "NearestNeighbour" ? nearest_population(stores, config.tsp) : Population{};
    const GaResult stage = run_ga(stores, config.tsp, cost, improve, config.seed, policy,
                                  initial.count() > 0 ? &initial : nullptr);
    tsp_stage = stage;
    result.tsp_order = stage.best_order;
    result.tsp_cost_px = stage.best_cost_px;
    result.evaluations += stage.evaluations;
    result.stages.push_back(make_stage_report("tsp", config.tsp, stage, config.history_stride));
  }

  // ------------------------------------------------------------------ stage 2: VRP cyclic sequence
  if (last_stage < 2) {
    result.wall_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    return result;
  }

  SplitOptions split_options = config.split;
  split_options.capacity = inst.capacity;

  const OrderCost vrp_cost = [&](const std::vector<NodeId>& order) {
    const SplitResult split = split_cyclic_sequence(inst, dist, order, split_options);
    return split.infeasible ? kLegacyInfeasibleCost : split.total_length_px;
  };

  // ga_solver_vrp_V2.m seeds its population from the TSP stage: chromosome 1 is the TSP optimum and
  // chromosomes 2..populationSize are the TSP stage's final population (optimalPath.finalChrom).
  // Individuals beyond that fall back to rotations of the TSP optimum.
  Population seeded(config.vrp.population_size, static_cast<int>(stores.size()));
  seeded.set_order(0, result.tsp_order);
  for (int i = 1; i < config.vrp.population_size; ++i) {
    if (i < tsp_stage.final_population.count() && tsp_stage.final_population.genes() == static_cast<int>(stores.size())) {
      seeded.set_order(i, tsp_stage.final_population.order(i));
    } else {
      std::vector<NodeId> rotated = result.tsp_order;
      std::rotate(rotated.begin(), rotated.begin() + static_cast<std::ptrdiff_t>(i % rotated.size()), rotated.end());
      seeded.set_order(i, rotated);
    }
  }

  {
    const LocalImprove improve = [&](const std::vector<NodeId>& order, double length) {
      if (!config.vrp.enable_two_opt) return order;
      const std::vector<NodeId> improved = two_opt_improve(order, length);
      // Two-opt changes the partition too, so the accepted fitness is recomputed by the splitter.
      const SplitResult split = split_cyclic_sequence(inst, dist, improved, split_options);
      return split.infeasible ? order : improved;
    };
    const GaResult stage = run_ga(stores, config.vrp, vrp_cost, improve, config.seed, policy, &seeded);
    result.evaluations += stage.evaluations;
    result.stages.push_back(make_stage_report("vrp", config.vrp, stage, config.history_stride));
    result.split_before_trip_opt = split_cyclic_sequence(inst, dist, stage.best_order, split_options);
  }

  if (result.split_before_trip_opt.infeasible) {
    throw std::runtime_error("stage 2 found no capacity-feasible split for the best cyclic sequence");
  }

  // ------------------------------------------------------------------ stage 3: per-trip tour optimisation
  long long trips_evaluations = 0;
  double trips_wall_ms = 0.0;

  // One GA run per extracted trip; the totals are reported as a single aggregate stage below.
  const auto optimise_route = [&](const Route& route) {
    Route improved = route;
    std::vector<NodeId> trip_stores(route.nodes.begin() + 1, route.nodes.end() - 1);
    if (trip_stores.size() < 3) return improved;

    const OrderCost cost = [&](const std::vector<NodeId>& order) { return path_length_px(dist, order); };
    const LocalImprove local = [&](const std::vector<NodeId>& order, double length) {
      return config.trips.enable_two_opt ? two_opt_improve(order, length) : order;
    };
    const Population initial =
        config.trips.init_mode == "NearestNeighbour" ? nearest_population(trip_stores, config.trips) : Population{};
    const GaResult stage = run_ga(trip_stores, config.trips, cost, local, config.seed, policy,
                                  initial.count() > 0 ? &initial : nullptr);
    trips_evaluations += stage.evaluations;
    trips_wall_ms += stage.wall_ms;
    const double original = path_length_px(dist, trip_stores);
    if (stage.best_cost_px < original) {
      improved.nodes.clear();
      improved.nodes.push_back(kDepotId);
      for (const NodeId store : stage.best_order) improved.nodes.push_back(store);
      improved.nodes.push_back(kDepotId);
      improved.length_px = stage.best_cost_px;
    }
    improved.demand = 0.0;
    for (std::size_t i = 1; i + 1 < improved.nodes.size(); ++i) {
      improved.demand += inst.demand[static_cast<std::size_t>(improved.nodes[i])];
    }
    return improved;
  };

  if (last_stage < 3) {
    result.routes = result.split_before_trip_opt.routes;
    for (const Route& route : result.routes) {
      const std::vector<NodeId> trip_stores(route.nodes.begin() + 1, route.nodes.end() - 1);
      const double length = path_length_px(dist, trip_stores);
      result.route_lengths_px.push_back(length);
      result.total_cost_px += length;
    }
    result.wall_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
    return result;
  }

  for (const Route& route : result.split_before_trip_opt.routes) {
    if (config.trips.generations > 0) {
      result.routes.push_back(optimise_route(route));
    } else {
      result.routes.push_back(route);
    }
  }

  for (const Route& route : result.routes) {
    std::vector<NodeId> trip_stores(route.nodes.begin() + 1, route.nodes.end() - 1);
    const double length = path_length_px(dist, trip_stores);
    result.route_lengths_px.push_back(length);
    result.total_cost_px += length;
    Route measured = route;
    measured.length_px = length;
    const std::string violation = limit_violation(measured, config.limits, config.time_model);
    if (!violation.empty()) result.limit_violations.push_back(violation);
  }

  // Stage 3 runs one GA per trip, so it is reported as a single aggregate stage. Benchmarks disable it
  // (generations == 0); the stage is still recorded so every run.json describes the same three stages.
  {
    StageReport trips;
    trips.name = "trips";
    trips.population_size = config.trips.population_size;
    trips.generations = config.trips.generations;
    trips.evaluations = trips_evaluations;
    trips.wall_ms = trips_wall_ms;
    trips.best_px = result.total_cost_px;
    trips.init_mode = config.trips.init_mode;
    trips.two_opt_enabled = config.trips.enable_two_opt;
    trips.history.push_back(GenerationRecord{config.trips.generations, result.total_cost_px,
                                             result.total_cost_px, result.total_cost_px,
                                             config.trips.swap_mutation_rate,
                                             config.trips.inversion_mutation_rate});
    result.stages.push_back(trips);
  }

  result.wall_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
  return result;
}

std::string describe_pipeline(const PipelineResult& r) {
  std::ostringstream out;
  out << std::fixed << std::setprecision(1) << "vrp pipeline '" << r.config.name << "'\n"
      << "  seed            : " << r.seed << "\n"
      << "  backend         : " << r.backend << " (" << r.threads << " threads)\n"
      << "  tsp tour        : " << r.tsp_cost_px << " px over " << r.tsp_order.size() << " stores\n"
      << "  trips           : " << r.routes.size() << "\n"
      << "  trip lengths px :";
  for (const double length : r.route_lengths_px) out << " " << length;
  out << "\n  total           : " << std::setprecision(3) << r.total_cost_px << " px\n"
      << "  wall            : " << std::setprecision(0) << r.wall_ms << " ms, " << r.evaluations
      << " evaluations\n";
  for (const StageReport& stage : r.stages) {
    out << "  stage " << stage.name << "      : " << stage.generations << " generations x "
        << stage.population_size << ", best " << std::setprecision(1) << stage.best_px << " px, "
        << stage.evaluations << " evals, " << std::setprecision(0) << stage.wall_ms << " ms\n";
  }
  if (!r.limit_violations.empty()) {
    out << "  limit violations  : " << r.limit_violations.size() << "\n";
    for (const std::string& violation : r.limit_violations) out << "    - " << violation << "\n";
  }
  return out.str();
}

}  // namespace vrp

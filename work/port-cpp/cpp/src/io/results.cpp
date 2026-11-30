#include "vrp/io/results.hpp"

#include <fstream>
#include <iomanip>
#include <sstream>

#include "vrp/core/instance.hpp"
#include "vrp/core/version.hpp"
#include "vrp/io/json.hpp"
#include "vrp/io/sha256.hpp"

namespace vrp::io {
namespace {

void write_text(const std::filesystem::path& path, const std::string& text) {
  std::ofstream out(path);
  if (!out) throw std::runtime_error("cannot write " + path.string());
  out << text;
}

}  // namespace

RunProvenance make_provenance(const std::filesystem::path& config_path,
                              const std::vector<std::filesystem::path>& data_files) {
  RunProvenance provenance;
  provenance.config_path = config_path.string();
  if (!config_path.empty() && std::filesystem::exists(config_path)) {
    provenance.config_sha256 = sha256_file(config_path);
  }
  std::string combined;
  for (const auto& file : data_files) {
    if (!std::filesystem::exists(file)) continue;
    const std::string digest = sha256_file(file);
    provenance.data_files.emplace_back(file.filename().string(), digest);
    combined += digest;
  }
  provenance.data_digest = sha256_hex(combined);
  return provenance;
}

std::string render_solution_csv(const PipelineResult& result, const Instance& inst, const DistanceMatrix& dist) {
  std::ostringstream out;
  out << "route_id,seq,from_id,to_id,leg_px,load_cum,truck_demand\n";
  out << std::fixed << std::setprecision(6);
  for (std::size_t r = 0; r < result.routes.size(); ++r) {
    const Route& route = result.routes[r];
    // load_cum is the demand already picked up when this leg starts; the truck empties its remaining
    // load at the depot at the end of the route.
    double remaining = route.demand;
    for (std::size_t i = 0; i + 1 < route.nodes.size(); ++i) {
      const NodeId from = route.nodes[i];
      const NodeId to = route.nodes[i + 1];
      const double load_before = remaining;
      out << r << ',' << i << ',' << from << ',' << to << ',' << dist.at(from, to) << ',' << load_before << ','
          << route.demand << '\n';
      if (to != kDepotId) remaining -= inst.demand[static_cast<std::size_t>(to)];
    }
  }
  return out.str();
}

JsonValue solution_to_json(const PipelineResult& result, const Instance& inst, const DistanceMatrix& dist,
                           const RunProvenance& provenance) {
  std::vector<JsonValue> routes;
  for (std::size_t r = 0; r < result.routes.size(); ++r) {
    const Route& route = result.routes[r];
    std::vector<JsonValue> legs;
    double remaining = route.demand;
    for (std::size_t i = 0; i + 1 < route.nodes.size(); ++i) {
      const NodeId from = route.nodes[i];
      const NodeId to = route.nodes[i + 1];
      legs.push_back(JsonValue::make_object({
          {"seq", JsonValue::make_number(static_cast<double>(i))},
          {"from_id", JsonValue::make_number(from)},
          {"to_id", JsonValue::make_number(to)},
          {"leg_px", JsonValue::make_number(dist.at(from, to))},
          {"load_cum", JsonValue::make_number(remaining)},
      }));
      if (to != kDepotId) remaining -= inst.demand[static_cast<std::size_t>(to)];
    }
    routes.push_back(JsonValue::make_object({
        {"route_id", JsonValue::make_number(static_cast<double>(r))},
        {"store_ids", JsonValue::make_array([&] {
             std::vector<JsonValue> stores;
             for (std::size_t i = 1; i + 1 < route.nodes.size(); ++i) {
               stores.push_back(JsonValue::make_number(route.nodes[i]));
             }
             return stores;
           }())},
        {"stores", JsonValue::make_number(static_cast<double>(route.nodes.size()) - 2.0)},
        {"truck_demand", JsonValue::make_number(route.demand)},
        {"tour_distance_px", JsonValue::make_number(route.length_px)},
        {"operating_time_h", JsonValue::make_number(operating_hours(route.length_px,
                                                                      static_cast<int>(route.nodes.size()) - 2,
                                                                      result.config.time_model))},
        {"legs", JsonValue::make_array(legs)},
    }));
  }

  std::vector<JsonValue> lengths;
  for (const double length : result.route_lengths_px) lengths.push_back(JsonValue::make_number(length));

  std::vector<JsonValue> violations;
  for (const std::string& violation : result.limit_violations) {
    violations.push_back(JsonValue::make_string(violation));
  }

  return JsonValue::make_object({
      {"schema_version", JsonValue::make_number(1)},
      {"units", JsonValue::make_object({
           {"cost", JsonValue::make_string("map pixel")},
           {"demand", JsonValue::make_string("legacy unit-less demand")},
           {"distance_matrix_note", JsonValue::make_string("integer at output only; internal arithmetic is double")},
       })},
      {"provenance", JsonValue::make_object({
           {"config", JsonValue::make_string(provenance.config_path)},
           {"config_sha256", JsonValue::make_string(provenance.config_sha256)},
           {"data_digest", JsonValue::make_string(provenance.data_digest)},
       })},
      {"total_px", JsonValue::make_number(result.total_cost_px)},
      {"trips", JsonValue::make_number(static_cast<double>(result.routes.size()))},
      {"trip_lengths_px", JsonValue::make_array(lengths)},
      {"limit_violations", JsonValue::make_array(violations)},
      {"routes", JsonValue::make_array(routes)},
      {"instance_store_count", JsonValue::make_number(inst.node_count - 1)},
  });
}

JsonValue run_metadata_to_json(const PipelineResult& result, const RunProvenance& provenance,
                              const Instance& inst, const std::string& instance_name) {
  std::vector<JsonValue> data_files;
  for (const auto& entry : provenance.data_files) {
    data_files.push_back(JsonValue::make_object({
        {"name", JsonValue::make_string(entry.first)},
        {"sha256", JsonValue::make_string(entry.second)},
    }));
  }

  std::vector<JsonValue> stages;
  for (const StageReport& stage : result.stages) {
    std::vector<JsonValue> history;
    for (const GenerationRecord& record : stage.history) {
      history.push_back(JsonValue::make_object({
          {"generation", JsonValue::make_number(record.generation)},
          {"best_px", JsonValue::make_number(record.best_px)},
          {"mean_px", JsonValue::make_number(record.mean_px)},
          {"worst_px", JsonValue::make_number(record.worst_px)},
          {"swap_rate", JsonValue::make_number(record.swap_rate)},
          {"inversion_rate", JsonValue::make_number(record.inversion_rate)},
      }));
    }
    stages.push_back(JsonValue::make_object({
        {"name", JsonValue::make_string(stage.name)},
        {"population_size", JsonValue::make_number(stage.population_size)},
        {"generations", JsonValue::make_number(stage.generations)},
        {"evaluations", JsonValue::make_number(static_cast<double>(stage.evaluations))},
        {"wall_ms", JsonValue::make_number(stage.wall_ms)},
        {"best_px", JsonValue::make_number(stage.best_px)},
        {"init_mode", JsonValue::make_string(stage.init_mode)},
        {"two_opt", JsonValue::make_bool(stage.two_opt_enabled)},
        {"history_stride", JsonValue::make_number(result.config.history_stride)},
        {"history", JsonValue::make_array(history)},
    }));
  }

  return JsonValue::make_object({
      {"schema_version", JsonValue::make_number(1)},
      {"tool", JsonValue::make_object({
           {"name", JsonValue::make_string("vrp-cli")},
           {"version", JsonValue::make_string(vrp::project_version())},
           {"toolchain", JsonValue::make_string(vrp::toolchain_report(vrp::tbb_backend_available()))},
           {"container", JsonValue::make_string(env_or_empty("VRP_IMAGE"))},
       })},
      {"instance", JsonValue::make_object({
           {"name", JsonValue::make_string(instance_name)},
           {"nodes", JsonValue::make_number(inst.node_count)},
           {"stores", JsonValue::make_number(inst.node_count - 1)},
           {"capacity", JsonValue::make_number(inst.capacity)},
           {"total_demand", JsonValue::make_number(total_demand(inst))},
       })},
      {"provenance", JsonValue::make_object({
           {"config", JsonValue::make_string(provenance.config_path)},
           {"config_sha256", JsonValue::make_string(provenance.config_sha256)},
           {"data_digest", JsonValue::make_string(provenance.data_digest)},
           {"data_files", JsonValue::make_array(data_files)},
       })},
      {"runtime", JsonValue::make_object({
           {"backend", JsonValue::make_string(result.backend)},
           {"threads_requested", JsonValue::make_number(result.config.threads)},
           {"threads_observed", JsonValue::make_number(result.threads)},
           {"seed", JsonValue::make_number(static_cast<double>(result.seed))},
           {"wall_ms", JsonValue::make_number(result.wall_ms)},
           {"evaluations", JsonValue::make_number(static_cast<double>(result.evaluations))},
       })},
      {"results", JsonValue::make_object({
           {"tsp_px", JsonValue::make_number(result.tsp_cost_px)},
           {"total_px", JsonValue::make_number(result.total_cost_px)},
           {"trips", JsonValue::make_number(static_cast<double>(result.routes.size()))},
           {"trip_lengths_px", JsonValue::make_array([&] {
                std::vector<JsonValue> lengths;
                for (const double length : result.route_lengths_px) lengths.push_back(JsonValue::make_number(length));
                return lengths;
            }())},
           {"limit_violations", JsonValue::make_array([&] {
                std::vector<JsonValue> violations;
                for (const std::string& violation : result.limit_violations) {
                  violations.push_back(JsonValue::make_string(violation));
                }
                return violations;
            }())},
       })},
      {"stages", JsonValue::make_array(stages)},
  });
}

std::vector<std::filesystem::path> write_results(const std::filesystem::path& out_dir,
                                                 const PipelineResult& result, const RunProvenance& provenance,
                                                 const Instance& inst, const DistanceMatrix& dist,
                                                 const std::string& instance_name) {
  std::filesystem::create_directories(out_dir);
  const std::filesystem::path run_path = out_dir / "run.json";
  const std::filesystem::path solution_path = out_dir / "solution.json";
  const std::filesystem::path csv_path = out_dir / "solution.csv";
  write_text(run_path, render_json(run_metadata_to_json(result, provenance, inst, instance_name)));
  write_text(solution_path, render_json(solution_to_json(result, inst, dist, provenance)));
  write_text(csv_path, render_solution_csv(result, inst, dist));
  return {run_path, solution_path, csv_path};
}

}  // namespace vrp::io

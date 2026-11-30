#include "vrp/io/config.hpp"

#include <stdexcept>

#include "vrp/io/json.hpp"
#include "vrp/io/sha256.hpp"

namespace vrp::io {
namespace {

GaConfig parse_stage(const JsonValue& value, const GaConfig& defaults, const std::string& name) {
  GaConfig stage = defaults;
  if (!value.is_object()) return stage;
  if (value.contains("population_size")) stage.population_size = value.at("population_size").as_int(defaults.population_size);
  if (value.contains("generations")) stage.generations = value.at("generations").as_int(defaults.generations);
  if (value.contains("crossover_rate")) stage.crossover_rate = value.at("crossover_rate").as_double(defaults.crossover_rate);
  if (value.contains("swap_mutation_rate")) stage.swap_mutation_rate = value.at("swap_mutation_rate").as_double(defaults.swap_mutation_rate);
  if (value.contains("inversion_mutation_rate")) stage.inversion_mutation_rate = value.at("inversion_mutation_rate").as_double(defaults.inversion_mutation_rate);
  if (value.contains("ticket_rate")) stage.ticket_rate = value.at("ticket_rate").as_double(defaults.ticket_rate);
  if (value.contains("enable_swap_mutation")) stage.enable_swap_mutation = value.at("enable_swap_mutation").as_bool(defaults.enable_swap_mutation);
  if (value.contains("enable_inversion_mutation")) stage.enable_inversion_mutation = value.at("enable_inversion_mutation").as_bool(defaults.enable_inversion_mutation);
  if (value.contains("enable_two_opt")) stage.enable_two_opt = value.at("enable_two_opt").as_bool(defaults.enable_two_opt);
  if (value.contains("two_opt_period")) stage.two_opt_period = value.at("two_opt_period").as_int(defaults.two_opt_period);
  if (value.contains("neighbours_to_check")) stage.neighbours_to_check = value.at("neighbours_to_check").as_int(defaults.neighbours_to_check);
  if (value.contains("adaptive_mutation")) stage.adaptive_mutation = value.at("adaptive_mutation").as_bool(defaults.adaptive_mutation);
  if (value.contains("period_alt")) stage.period_alt = value.at("period_alt").as_int(defaults.period_alt);
  if (value.contains("swap_mutation_delta")) stage.swap_mutation_delta = value.at("swap_mutation_delta").as_double(defaults.swap_mutation_delta);
  if (value.contains("ticket_rate_high")) stage.ticket_rate_high = value.at("ticket_rate_high").as_double(defaults.ticket_rate_high);
  if (value.contains("init_mode")) stage.init_mode = value.at("init_mode").as_string(defaults.init_mode);

  std::string error;
  if (!validate_ga_config(stage, error)) throw std::invalid_argument("stage '" + name + "': " + error);
  return stage;
}

}  // namespace

PipelineConfig load_run_config(const std::filesystem::path& path) {
  const JsonValue root = parse_json_file(path);
  if (!root.is_object()) throw std::runtime_error("config must be a JSON object: " + path.string());
  const int schema = root.at("schema_version").as_int(0);
  if (schema != 1) throw std::runtime_error("unsupported config schema_version in " + path.string());

  PipelineConfig config;
  config.name = root.at("name").as_string("custom");
  config.seed = static_cast<std::uint64_t>(root.at("seed").as_int(0));
  config.instance = root.at("instance").as_string("711");
  config.backend = root.at("backend").as_string("sequential");
  config.threads = root.at("threads").as_int(0);
  config.history_stride = root.at("history_stride").as_int(100);

  const JsonValue stages = root.at("stages");
  config.tsp = parse_stage(stages.at("tsp"), config.tsp, "tsp");
  config.vrp = parse_stage(stages.at("vrp"), config.vrp, "vrp");
  config.trips = parse_stage(stages.at("trips"), config.trips, "trips");

  const JsonValue split = root.at("split");
  if (split.is_object()) {
    if (split.contains("capacity")) config.split.capacity = split.at("capacity").as_double(config.split.capacity);
    const std::string mode = split.at("mode").as_string("capacity_only");
    if (mode == "capacity_only") config.split.mode = SplitMode::CapacityOnly;
    else if (mode == "extended") config.split.mode = SplitMode::Extended;
    else throw std::runtime_error("split.mode must be capacity_only or extended (got '" + mode + "')");
    config.split.max_route_length_px = split.at("max_route_length_px").as_double(0.0);
    config.split.max_operating_hours = split.at("max_operating_hours").as_double(0.0);
  }

  const JsonValue limits = root.at("limits");
  if (limits.is_object()) {
    config.limits.enforce_distance = limits.at("enforce_distance").as_bool(false);
    config.limits.enforce_time = limits.at("enforce_time").as_bool(false);
    config.limits.max_route_length_px = limits.at("max_route_length_px").as_double(0.0);
    config.limits.max_operating_hours = limits.at("max_operating_hours").as_double(0.0);
  }

  const JsonValue time_model = root.at("time_model");
  if (time_model.is_object()) {
    config.time_model.k1_hours_per_px = time_model.at("k1_hours_per_px").as_double(config.time_model.k1_hours_per_px);
    config.time_model.k2_hours_per_stop = time_model.at("k2_hours_per_stop").as_double(config.time_model.k2_hours_per_stop);
  }

  if (config.backend != "sequential" && config.backend != "tbb") {
    throw std::runtime_error("config backend must be sequential or tbb (got '" + config.backend + "')");
  }
  if (config.backend == "tbb" && !vrp::tbb_backend_available()) {
    throw std::runtime_error("config requests the tbb backend but this binary was built without oneTBB");
  }

  std::string stage_error;
  if (!validate_ga_config(config.tsp, stage_error) || !validate_ga_config(config.vrp, stage_error) ||
      !validate_ga_config(config.trips, stage_error)) {
    throw std::runtime_error("invalid GA stage configuration: " + stage_error);
  }
  return config;
}

JsonValue run_config_to_json(const PipelineConfig& config) {
  const auto stage = [](const GaConfig& ga) {
    return JsonValue::make_object({
        {"population_size", JsonValue::make_number(ga.population_size)},
        {"generations", JsonValue::make_number(ga.generations)},
        {"crossover_rate", JsonValue::make_number(ga.crossover_rate)},
        {"swap_mutation_rate", JsonValue::make_number(ga.swap_mutation_rate)},
        {"inversion_mutation_rate", JsonValue::make_number(ga.inversion_mutation_rate)},
        {"ticket_rate", JsonValue::make_number(ga.ticket_rate)},
        {"enable_swap_mutation", JsonValue::make_bool(ga.enable_swap_mutation)},
        {"enable_inversion_mutation", JsonValue::make_bool(ga.enable_inversion_mutation)},
        {"enable_two_opt", JsonValue::make_bool(ga.enable_two_opt)},
        {"two_opt_period", JsonValue::make_number(ga.two_opt_period)},
        {"neighbours_to_check", JsonValue::make_number(ga.neighbours_to_check)},
        {"adaptive_mutation", JsonValue::make_bool(ga.adaptive_mutation)},
        {"period_alt", JsonValue::make_number(ga.period_alt)},
        {"swap_mutation_delta", JsonValue::make_number(ga.swap_mutation_delta)},
        {"ticket_rate_high", JsonValue::make_number(ga.ticket_rate_high)},
        {"init_mode", JsonValue::make_string(ga.init_mode)},
    });
  };

  return JsonValue::make_object({
      {"schema_version", JsonValue::make_number(1)},
      {"name", JsonValue::make_string(config.name)},
      {"instance", JsonValue::make_string(config.instance)},
      {"seed", JsonValue::make_number(static_cast<double>(config.seed))},
      {"backend", JsonValue::make_string(config.backend)},
      {"threads", JsonValue::make_number(config.threads)},
      {"history_stride", JsonValue::make_number(config.history_stride)},
      {"split", JsonValue::make_object({
           {"capacity", JsonValue::make_number(config.split.capacity)},
           {"mode", JsonValue::make_string(config.split.mode == SplitMode::CapacityOnly ? "capacity_only"
                                                                                        : "extended")},
           {"max_route_length_px", JsonValue::make_number(config.split.max_route_length_px)},
           {"max_operating_hours", JsonValue::make_number(config.split.max_operating_hours)},
       })},
      {"limits", JsonValue::make_object({
           {"enforce_distance", JsonValue::make_bool(config.limits.enforce_distance)},
           {"enforce_time", JsonValue::make_bool(config.limits.enforce_time)},
           {"max_route_length_px", JsonValue::make_number(config.limits.max_route_length_px)},
           {"max_operating_hours", JsonValue::make_number(config.limits.max_operating_hours)},
       })},
      {"time_model", JsonValue::make_object({
           {"k1_hours_per_px", JsonValue::make_number(config.time_model.k1_hours_per_px)},
           {"k2_hours_per_stop", JsonValue::make_number(config.time_model.k2_hours_per_stop)},
       })},
      {"stages", JsonValue::make_object({{"tsp", stage(config.tsp)},
                                         {"vrp", stage(config.vrp)},
                                         {"trips", stage(config.trips)}})},
  });
}

}  // namespace vrp::io

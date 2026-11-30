#include "vrp/pipeline/sweep.hpp"

#include "vrp/io/json.hpp"
#include "vrp/parallel/execution.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <sstream>
#include <utility>

namespace vrp {

std::vector<SweepRun> run_sweep(const Instance& inst, const DistanceMatrix& dist, const SweepRequest& request) {
  const std::size_t count = static_cast<std::size_t>(request.seeds > 0 ? request.seeds : 1);
  std::vector<SweepRun> runs(count);
  for (std::size_t index = 0; index < count; ++index) runs[index].seed = request.seed_base + index;

  const int workers = request.parallel_seeds;
  if (workers > 1) {
    // Each worker runs one complete pipeline with a sequential inner policy: the parallelism lives between
    // seeds, never inside a seed, so a swept run reproduces the standalone run of that seed exactly.
    set_thread_budget(static_cast<std::size_t>(workers));
    parallel_for(0, count, ExecutionPolicy::Tbb, [&](std::size_t index) {
      PipelineConfig config = request.base;
      config.seed = runs[index].seed;
      PipelineResult result = run_pipeline(inst, dist, config, ExecutionPolicy::Sequential, request.last_stage);
      result.backend = "tbb-seeds";
      result.threads = workers;
      runs[index].result = std::move(result);
    });
    set_thread_budget(0);
  } else {
    const ExecutionPolicy policy =
        request.base.backend == "tbb" ? ExecutionPolicy::Tbb : ExecutionPolicy::Sequential;
    for (std::size_t index = 0; index < count; ++index) {
      PipelineConfig config = request.base;
      config.seed = runs[index].seed;
      runs[index].result = run_pipeline(inst, dist, config, policy, request.last_stage);
    }
  }

  std::sort(runs.begin(), runs.end(),
            [](const SweepRun& a, const SweepRun& b) { return a.seed < b.seed; });
  return runs;
}

std::string describe_sweep(const std::vector<SweepRun>& runs, const SweepRequest& request, double wall_ms) {
  std::ostringstream out;
  double best = 0.0;
  double total = 0.0;
  long long evaluations = 0;
  for (const SweepRun& run : runs) {
    if (best == 0.0 || run.result.total_cost_px < best) best = run.result.total_cost_px;
    total += run.result.total_cost_px;
    evaluations += run.result.evaluations;
  }
  const double mean = runs.empty() ? 0.0 : total / static_cast<double>(runs.size());

  out << "vrp sweep '" << request.base.name << "' on " << request.base.instance << '\n'
      << "  seeds           : " << request.seed_base << ".." << request.seed_base + request.seeds - 1
      << " (" << runs.size() << " runs)\n"
      << "  seed workers    : " << (request.parallel_seeds > 1 ? std::to_string(request.parallel_seeds) + " (tbb)"
                                                                : "1 (sequential)")
      << '\n'
      << "  wall            : " << wall_ms << " ms total, " << evaluations << " evaluations\n"
      << "  total px        : best " << best << ", mean " << mean << '\n';
  for (const SweepRun& run : runs) {
    out << "    seed " << run.seed << "  total " << run.result.total_cost_px << " px  trips "
        << run.result.routes.size() << "  tsp " << run.result.tsp_cost_px << " px  " << run.result.wall_ms
        << " ms  " << run.result.evaluations << " evals\n";
  }
  return out.str();
}

std::string sweep_summary_to_json(const std::filesystem::path& out_dir, const std::vector<SweepRun>& runs,
                                  const SweepRequest& request, double wall_ms, const std::string& config_path) {
  std::vector<io::JsonValue> records;
  records.reserve(runs.size());
  double best = 0.0;
  double total = 0.0;
  for (const SweepRun& run : runs) {
    const PipelineResult& result = run.result;
    if (best == 0.0 || result.total_cost_px < best) best = result.total_cost_px;
    total += result.total_cost_px;

    std::vector<io::JsonValue> trips;
    for (double length : result.route_lengths_px) trips.push_back(io::JsonValue::make_number(length));

    records.push_back(io::JsonValue::make_object({
        {"run", io::JsonValue::make_string(out_dir.filename().string() + "-" + std::to_string(run.seed))},
        {"seed", io::JsonValue::make_number(static_cast<double>(run.seed))},
        {"instance", io::JsonValue::make_string(result.config.instance)},
        {"tsp_px", io::JsonValue::make_number(result.tsp_cost_px)},
        {"total_px", io::JsonValue::make_number(result.total_cost_px)},
        {"trips", io::JsonValue::make_number(static_cast<double>(result.routes.size()))},
        {"trip_lengths_px", io::JsonValue::make_array(trips)},
        {"evaluations", io::JsonValue::make_number(static_cast<double>(result.evaluations))},
        {"wall_ms", io::JsonValue::make_number(result.wall_ms)},
        {"backend", io::JsonValue::make_string(result.backend)},
        {"threads", io::JsonValue::make_number(result.threads)},
    }));
  }

  const double mean = runs.empty() ? 0.0 : total / static_cast<double>(runs.size());
  const io::JsonValue summary = io::JsonValue::make_object({
      {"schema_version", io::JsonValue::make_number(1.0)},
      {"config", io::JsonValue::make_string(config_path)},
      {"instance", io::JsonValue::make_string(request.base.instance)},
      {"seed_base", io::JsonValue::make_number(static_cast<double>(request.seed_base))},
      {"seeds", io::JsonValue::make_number(static_cast<double>(request.seeds))},
      {"parallel_seeds", io::JsonValue::make_number(static_cast<double>(request.parallel_seeds))},
      {"wall_ms", io::JsonValue::make_number(wall_ms)},
      {"best_total_px", io::JsonValue::make_number(best)},
      {"mean_total_px", io::JsonValue::make_number(mean)},
      {"runs", io::JsonValue::make_array(records)},
  });
  return io::render_json(summary);
}

std::filesystem::path write_sweep_summary(const std::filesystem::path& out_dir, const std::vector<SweepRun>& runs,
                                          const SweepRequest& request, double wall_ms,
                                          const std::string& config_path) {
  std::filesystem::create_directories(out_dir);
  const std::filesystem::path path = out_dir / "sweep.json";
  std::ofstream file(path);
  file << sweep_summary_to_json(out_dir, runs, request, wall_ms, config_path) << '\n';
  return path;
}

}  // namespace vrp

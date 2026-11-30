#include "vrp/pipeline/report.hpp"

#include <iomanip>
#include <sstream>

#include "vrp/core/instance.hpp"
#include "vrp/core/version.hpp"
#include "vrp/parallel/execution.hpp"

namespace vrp {

PipelineReport summarize(const Instance& inst, const DistanceMatrix& dist) {
  PipelineReport report;
  report.node_count = inst.node_count;
  report.store_count = inst.node_count - 1;
  report.capacity = inst.capacity;
  report.total_demand = total_demand(inst);
  report.implied_minimum_vehicles = implied_minimum_vehicles(inst);
  report.toolchain = toolchain_report(tbb_backend_available());

  const int n = inst.node_count;
  double sum = 0.0;
  long pairs = 0;
  report.min_pair_px = 0.0;
  report.max_pair_px = 0.0;
  for (int i = 0; i < n; ++i) {
    for (int j = i + 1; j < n; ++j) {
      const double d = dist.at(i, j);
      if (pairs == 0 || d < report.min_pair_px) report.min_pair_px = d;
      if (pairs == 0 || d > report.max_pair_px) report.max_pair_px = d;
      sum += d;
      ++pairs;
    }
  }
  report.mean_pair_px = pairs > 0 ? sum / static_cast<double>(pairs) : 0.0;
  return report;
}

std::string render_report(const PipelineReport& r) {
  std::ostringstream out;
  out << "vrp-cli " << project_version() << "\n"
      << "  data dir        : " << r.data_dir << "\n"
      << "  nodes           : " << r.node_count << " (1 depot + " << r.store_count << " stores)\n"
      << "  capacity        : " << r.capacity << "\n"
      << "  total demand    : " << r.total_demand << "\n"
      << "  implied vehicles: " << r.implied_minimum_vehicles << "\n"
      << std::fixed << std::setprecision(1)
      << "  pair distance   : min " << r.min_pair_px << " / mean " << r.mean_pair_px << " / max "
      << r.max_pair_px << " px\n"
      << "  toolchain       : " << r.toolchain;
  return out.str();
}

}  // namespace vrp

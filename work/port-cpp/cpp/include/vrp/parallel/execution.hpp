#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace vrp {

// The parallel seam (concept §5.3). Algorithm domains call these functions and never include a
// parallel library directly; only src/parallel/tbb/ may know about oneTBB.
enum class ExecutionPolicy { Sequential, Tbb };

ExecutionPolicy resolve_policy(ExecutionPolicy requested);
bool tbb_backend_available();

struct BackendInfo {
  std::string name;              // "sequential" or "tbb"
  std::size_t threads = 1;       // effective thread budget
  std::size_t hardware = 1;      // what the machine reports
};
BackendInfo backend_info(ExecutionPolicy policy);

// Caps the parallel backend's worker count for the rest of the process (0 lifts the cap). The sequential
// backend ignores it. backend_info() reports the cap as the effective thread budget, which is what makes
// the gate V8 determinism matrix (1 / 2 / 4 / 8 threads) reproducible from a single run.
void set_thread_budget(std::size_t threads);

// Indexed loop over [begin, end). fn(i) must be independent of other iterations.
void parallel_for(std::size_t begin, std::size_t end, ExecutionPolicy policy,
                  const std::function<void(std::size_t)>& fn, std::size_t grain = 1);

// Chunked reduction with a backend-independent accumulation order (gate V8 determinism).
std::size_t chunk_size(std::size_t n);
double reduce_sum(const std::vector<double>& values, ExecutionPolicy policy);

std::size_t available_parallelism();

}  // namespace vrp

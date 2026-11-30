#include "vrp/parallel/execution.hpp"

#include <algorithm>
#include <thread>

#ifdef VRP_WITH_TBB
#include "vrp/parallel/tbb_backend.hpp"
#endif

namespace vrp {

namespace {
std::size_t g_thread_budget = 0;   // 0 = leave the choice to the backend
}

void set_thread_budget(std::size_t threads) {
  g_thread_budget = threads;
#ifdef VRP_WITH_TBB
  if (tbb_backend_compiled()) set_thread_budget_tbb(threads);
#endif
}

ExecutionPolicy resolve_policy(ExecutionPolicy requested) {
#ifdef VRP_WITH_TBB
  if (requested == ExecutionPolicy::Tbb && tbb_backend_compiled()) return ExecutionPolicy::Tbb;
#else
  (void)requested;
#endif
  return ExecutionPolicy::Sequential;
}

bool tbb_backend_available() {
#ifdef VRP_WITH_TBB
  return tbb_backend_compiled();
#else
  return false;
#endif
}

std::size_t available_parallelism() {
  const std::size_t hardware = std::thread::hardware_concurrency();
  return hardware == 0 ? 1 : hardware;
}

BackendInfo backend_info(ExecutionPolicy policy) {
  BackendInfo info;
  info.hardware = available_parallelism();
  if (resolve_policy(policy) == ExecutionPolicy::Tbb) {
    info.name = "tbb";
    info.threads = g_thread_budget > 0 ? g_thread_budget : info.hardware;
  } else {
    info.name = "sequential";
    info.threads = 1;
  }
  return info;
}

void parallel_for(std::size_t begin, std::size_t end, ExecutionPolicy policy,
                  const std::function<void(std::size_t)>& fn, std::size_t grain) {
  if (begin >= end) return;
#ifdef VRP_WITH_TBB
  if (resolve_policy(policy) == ExecutionPolicy::Tbb) {
    parallel_for_tbb(begin, end, fn, grain == 0 ? 1 : grain);
    return;
  }
#else
  (void)policy;
  (void)grain;   // no grain size without a parallel backend
#endif
  for (std::size_t i = begin; i < end; ++i) fn(i);
}

std::size_t chunk_size(std::size_t n) {
  constexpr std::size_t kChunk = 4096;
  return n < kChunk ? n : kChunk;
}

double reduce_sum(const std::vector<double>& values, ExecutionPolicy policy) {
  const std::size_t n = values.size();
  if (n == 0) return 0.0;

  const std::size_t chunk = chunk_size(n);
  const std::size_t chunks = (n + chunk - 1) / chunk;
  std::vector<double> partial(chunks, 0.0);

  const auto sum_range = [&](std::size_t c) {
    const std::size_t begin = c * chunk;
    const std::size_t end = std::min(n, begin + chunk);
    double acc = 0.0;
    for (std::size_t i = begin; i < end; ++i) acc += values[i];
    partial[c] = acc;
  };

  if (resolve_policy(policy) == ExecutionPolicy::Tbb) {
    parallel_for(0, chunks, ExecutionPolicy::Tbb, [&](std::size_t c) { sum_range(c); });
  } else {
    for (std::size_t c = 0; c < chunks; ++c) sum_range(c);
  }

  double total = 0.0;  // combining order is fixed: ascending chunk index
  for (const double value : partial) total += value;
  return total;
}

}  // namespace vrp

#include "vrp/parallel/execution.hpp"

#include <algorithm>

#ifdef VRP_WITH_TBB
#include <tbb/tbb.h>
#endif

namespace vrp {
namespace {

void sum_chunk(const std::vector<double>& values, std::size_t begin, std::size_t end, double* out) {
  double acc = 0.0;
  for (std::size_t i = begin; i < end; ++i) acc += values[i];
  *out = acc;
}

}  // namespace

ExecutionPolicy resolve_policy(ExecutionPolicy requested) {
#ifdef VRP_WITH_TBB
  if (requested == ExecutionPolicy::Tbb) return ExecutionPolicy::Tbb;
#else
  (void)requested;
#endif
  return ExecutionPolicy::Sequential;
}

bool tbb_backend_available() {
#ifdef VRP_WITH_TBB
  return true;
#else
  return false;
#endif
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

  const ExecutionPolicy effective = resolve_policy(policy);

  const auto run_sequential = [&]() {
    for (std::size_t c = 0; c < chunks; ++c) {
      const std::size_t begin = c * chunk;
      sum_chunk(values, begin, std::min(n, begin + chunk), &partial[c]);
    }
  };

#ifdef VRP_WITH_TBB
  if (effective == ExecutionPolicy::Tbb) {
    tbb::parallel_for(std::size_t{0}, chunks, std::size_t{1}, [&](std::size_t c) {
      const std::size_t begin = c * chunk;
      sum_chunk(values, begin, std::min(n, begin + chunk), &partial[c]);
    });
  } else {
    run_sequential();
  }
#else
  (void)effective;
  run_sequential();
#endif

  double total = 0.0;  // combining order is fixed: ascending chunk index
  for (const double value : partial) total += value;
  return total;
}

}  // namespace vrp

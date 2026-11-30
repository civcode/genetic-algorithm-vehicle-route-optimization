// The only translation unit in the project that includes oneTBB (concept §5.3).
#ifdef VRP_WITH_TBB

#include "vrp/parallel/tbb_backend.hpp"

#include <oneapi/tbb/parallel_for.h>
#include <oneapi/tbb/task_arena.h>

namespace vrp {

bool tbb_backend_compiled() { return true; }

void parallel_for_tbb(std::size_t begin, std::size_t end, const std::function<void(std::size_t)>& fn,
                      std::size_t grain) {
  oneapi::tbb::parallel_for(
      oneapi::tbb::blocked_range<std::size_t>(begin, end, grain == 0 ? 1 : grain),
      [&](const oneapi::tbb::blocked_range<std::size_t>& range) {
        for (std::size_t i = range.begin(); i != range.end(); ++i) fn(i);
      });
}

}  // namespace vrp

#endif

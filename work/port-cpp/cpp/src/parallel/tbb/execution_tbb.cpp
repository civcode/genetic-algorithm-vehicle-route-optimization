// The only translation unit in the project that includes oneTBB (concept §5.3).
#ifdef VRP_WITH_TBB

#include "vrp/parallel/tbb_backend.hpp"

#include <oneapi/tbb/global_control.h>
#include <oneapi/tbb/parallel_for.h>
#include <oneapi/tbb/task_arena.h>

#include <memory>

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

void set_thread_budget_tbb(std::size_t threads) {
  // max_allowed_parallelism counts the calling thread, so a budget of 1 keeps everything on the caller.
  // The control object outlives the run: the pipeline issues its parallel_for calls from this thread.
  static std::unique_ptr<oneapi::tbb::global_control> control;
  if (threads == 0) {
    control.reset();
    return;
  }
  control = std::make_unique<oneapi::tbb::global_control>(
      oneapi::tbb::global_control::max_allowed_parallelism, threads < 1 ? 1 : threads);
}

}  // namespace vrp

#endif

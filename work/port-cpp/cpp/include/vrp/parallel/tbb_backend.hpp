#pragma once

#include <cstddef>
#include <functional>

namespace vrp {

// Implemented only in src/parallel/tbb/. Declared here so vrp_parallel can dispatch to it.
bool tbb_backend_compiled();
void parallel_for_tbb(std::size_t begin, std::size_t end, const std::function<void(std::size_t)>& fn,
                      std::size_t grain);
void set_thread_budget_tbb(std::size_t threads);

}  // namespace vrp

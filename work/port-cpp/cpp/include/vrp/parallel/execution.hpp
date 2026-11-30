#pragma once

#include <cstddef>
#include <vector>

namespace vrp {

// The parallel seam (concept §5.3): algorithm domains receive a policy and stay backend-agnostic.
// Sequential is the default everywhere; milestone M8 turns on the oneTBB backend.
enum class ExecutionPolicy { Sequential, Tbb };

ExecutionPolicy resolve_policy(ExecutionPolicy requested);
bool tbb_backend_available();

// Chunking is fixed and backend-independent so parallel and sequential results stay
// bit-identical (gate V8 determinism).
std::size_t chunk_size(std::size_t n);
double reduce_sum(const std::vector<double>& values, ExecutionPolicy policy);

}  // namespace vrp

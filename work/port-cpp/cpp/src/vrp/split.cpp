#include "vrp/vrp/split.hpp"

#include <stdexcept>

namespace vrp {

SplitResult split_cyclic_sequence(const Instance& /*inst*/, const DistanceMatrix& /*dist*/,
                                  const std::vector<NodeId>& /*cyclic_order*/,
                                  const SplitOptions& /*options*/) {
  throw std::logic_error("split_cyclic_sequence lands in milestone M4 (splitting-DP parity, gate V4)");
}

}  // namespace vrp

#pragma once

#include <cstddef>
#include <vector>

#include "vrp/core/types.hpp"

namespace vrp {

// Dense n x n matrix, row-major, doubles. Integerised values only ever appear at the IO boundary
// (concept §4.3: internal arithmetic stays in double).
class DistanceMatrix {
 public:
  DistanceMatrix() = default;
  explicit DistanceMatrix(std::size_t n) : values_(n * n, 0.0), n_(n) {}

  std::size_t size() const { return n_; }
  bool empty() const { return n_ == 0; }
  double at(NodeId from, NodeId to) const;
  void set(NodeId from, NodeId to, double value);

  // Returns the number of off-diagonal asymmetries; optionally reports the worst |delta|.
  std::size_t asymmetries(double* worst_delta = nullptr) const;

 private:
  std::vector<double> values_;
  std::size_t n_ = 0;
};

}  // namespace vrp

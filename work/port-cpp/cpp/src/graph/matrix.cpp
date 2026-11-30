#include "vrp/graph/matrix.hpp"

#include <cmath>
#include <stdexcept>

namespace vrp {

double DistanceMatrix::at(NodeId from, NodeId to) const {
  if (from < 0 || to < 0 || static_cast<std::size_t>(from) >= n_ || static_cast<std::size_t>(to) >= n_) {
    throw std::out_of_range("distance matrix index out of range");
  }
  return values_[static_cast<std::size_t>(from) * n_ + static_cast<std::size_t>(to)];
}

void DistanceMatrix::set(NodeId from, NodeId to, double value) {
  if (from < 0 || to < 0 || static_cast<std::size_t>(from) >= n_ || static_cast<std::size_t>(to) >= n_) {
    throw std::out_of_range("distance matrix index out of range");
  }
  values_[static_cast<std::size_t>(from) * n_ + static_cast<std::size_t>(to)] = value;
}

std::size_t DistanceMatrix::asymmetries(double* worst_delta) const {
  std::size_t count = 0;
  double worst = 0.0;
  for (std::size_t i = 0; i < n_; ++i) {
    for (std::size_t j = i + 1; j < n_; ++j) {
      const double delta = std::fabs(values_[i * n_ + j] - values_[j * n_ + i]);
      if (delta > 0.0) {
        ++count;
        if (delta > worst) worst = delta;
      }
    }
  }
  if (worst_delta != nullptr) *worst_delta = worst;
  return count;
}

}  // namespace vrp

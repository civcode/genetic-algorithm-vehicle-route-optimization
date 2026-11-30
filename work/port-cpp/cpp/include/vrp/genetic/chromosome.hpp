#pragma once

#include <cstdint>
#include <vector>

#include "vrp/core/types.hpp"

namespace vrp {

// Flat row-major chromosome storage (concept §5.4): one buffer, fixed stride, so a task can own a
// disjoint row and a future parallel backend touches equally sized slices.
class Population {
 public:
  Population() = default;
  Population(int count, int genes)
      : data_(static_cast<std::size_t>(count) * static_cast<std::size_t>(genes), 0), count_(count), genes_(genes) {}

  int count() const { return count_; }
  int genes() const { return genes_; }

  const std::int32_t* row(int index) const { return data_.data() + static_cast<std::size_t>(index) * genes_; }
  std::int32_t* row(int index) { return data_.data() + static_cast<std::size_t>(index) * genes_; }

  std::vector<NodeId> order(int index) const {
    const std::int32_t* source = row(index);
    return std::vector<NodeId>(source, source + genes_);
  }

  void set_order(int index, const std::vector<NodeId>& order) {
    std::int32_t* target = row(index);
    for (int i = 0; i < genes_; ++i) target[i] = static_cast<std::int32_t>(order[static_cast<std::size_t>(i)]);
  }

  void copy_row(int dst, int src) {
    const std::int32_t* from = row(src);
    std::int32_t* to = row(dst);
    for (int i = 0; i < genes_; ++i) to[i] = from[i];
  }

  void copy_from(const Population& other) {
    data_ = other.data_;
    count_ = other.count_;
    genes_ = other.genes_;
  }

 private:
  std::vector<std::int32_t> data_;
  int count_ = 0;
  int genes_ = 0;
};

}  // namespace vrp

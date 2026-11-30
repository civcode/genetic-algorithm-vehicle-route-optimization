#pragma once

#include <cstddef>
#include <vector>

namespace vrp {

// Per-task reusable buffers so the hot loops never allocate (concept §5.4).
// A pool slot is owned by one task at a time; slots are indexed by task id, never shared.
struct ScratchSlot {
  std::vector<double> cost;        // splitting DP: V values
  std::vector<double> segment_cost;
  std::vector<int> predecessor;
  std::vector<int> order;          // scratch chromosome copy
  std::vector<int> buffer;
};

class ScratchPool {
 public:
  explicit ScratchPool(std::size_t slots = 1) : slots_(slots) {}

  ScratchSlot& slot(std::size_t index) {
    if (index >= slots_.size()) slots_.resize(index + 1);
    return slots_[index];
  }

  std::size_t size() const { return slots_.size(); }

  // Reserves the buffers a splitting DP of the given size needs.
  static void prepare(ScratchSlot& slot, std::size_t n) {
    if (slot.cost.size() != n + 1) slot.cost.assign(n + 1, 0.0);
    if (slot.segment_cost.size() != n + 1) slot.segment_cost.assign(n + 1, 0.0);
    if (slot.predecessor.size() != n + 1) slot.predecessor.assign(n + 1, 0);
    if (slot.order.size() != n) slot.order.assign(n, 0);
    if (slot.buffer.size() != n) slot.buffer.assign(n, 0);
  }

 private:
  std::vector<ScratchSlot> slots_;
};

}  // namespace vrp

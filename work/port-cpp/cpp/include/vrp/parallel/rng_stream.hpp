#pragma once

#include <cstdint>

namespace vrp {

// Determinism contract (concept §5.1 rule 5): randomness is keyed, never chained.
//
// Every draw site owns a generator identified by (run_seed, stage, generation, individual, op).
// No generator is shared across individuals, generations or stages, so results cannot depend on
// evaluation order or thread count. A single shared generator advanced in loop order is banned.
struct StreamKey {
  std::uint64_t run_seed = 0;
  std::uint32_t stage = 0;        // 1 = tsp, 2 = vrp, 3 = trips, 4 = init
  std::uint32_t generation = 0;
  std::uint32_t individual = 0;
  std::uint32_t op = 0;           // 1 = selection, 2 = crossover, 3 = mutation, 4 = init, 5 = local search
};

inline StreamKey make_key(std::uint64_t seed, std::uint32_t stage, std::uint32_t generation,
                          std::uint32_t individual, std::uint32_t op) {
  return StreamKey{seed, stage, generation, individual, op};
}

// Local stream for one draw site. Consecutive draws advance this private stream only.
class KeyedRng {
 public:
  explicit KeyedRng(StreamKey key);

  double uniform();                              // [0, 1)
  bool bernoulli(double probability);            // true with probability
  int integer(int bound_exclusive);              // uniform in [0, bound_exclusive)
  std::uint64_t next_u64();

  const StreamKey& key() const { return key_; }

 private:
  StreamKey key_;
  std::uint64_t state_;
};

// One integer per (key, index): used for permutation draws without pulling a long stream.
int keyed_index(StreamKey key, int bound_exclusive);

}  // namespace vrp

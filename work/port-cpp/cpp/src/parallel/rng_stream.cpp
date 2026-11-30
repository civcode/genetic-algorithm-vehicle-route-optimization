#include "vrp/parallel/rng_stream.hpp"

#include <random>

namespace vrp {
namespace {

// splitmix64 finalizer: mixes the key fields into a well-distributed 64-bit seed.
std::uint64_t mix(std::uint64_t value) {
  value += 0x9e3779b97f4a7c15ULL;
  std::uint64_t z = value;
  z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31);
}

std::uint64_t seed_for(const StreamKey& key) {
  std::uint64_t h = mix(key.run_seed);
  h = mix(h ^ (mix(static_cast<std::uint64_t>(key.stage) + 0x12345678ULL) << 1));
  h = mix(h ^ mix(static_cast<std::uint64_t>(key.generation) + 0x9e3779b9ULL));
  h = mix(h ^ mix(static_cast<std::uint64_t>(key.individual) + 0x85ebca6bULL));
  h = mix(h ^ mix(static_cast<std::uint64_t>(key.op) + 0xc2b2ae35ULL));
  return h;
}

}  // namespace

KeyedRng::KeyedRng(StreamKey key) : key_(key), state_(seed_for(key)) {}

std::uint64_t KeyedRng::next_u64() {
  // xorshift64*: deterministic, no shared state, cheap enough for GA operator draws.
  state_ ^= state_ >> 12;
  state_ ^= state_ << 25;
  state_ ^= state_ >> 27;
  return state_ * 0x2545F4914F6CDD1DULL;
}

double KeyedRng::uniform() {
  // 53 bits of mantissa -> a double in [0, 1) without bias from the 64-bit word.
  return static_cast<double>(next_u64() >> 11) * (1.0 / 9007199254740992.0);
}

bool KeyedRng::bernoulli(double probability) {
  if (probability <= 0.0) return false;
  if (probability >= 1.0) return true;
  return uniform() < probability;
}

int KeyedRng::integer(int bound_exclusive) {
  if (bound_exclusive <= 0) return 0;
  return static_cast<int>(next_u64() % static_cast<std::uint64_t>(bound_exclusive));
}

int keyed_index(StreamKey key, int bound_exclusive) {
  KeyedRng rng(key);
  return rng.integer(bound_exclusive);
}

}  // namespace vrp

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using Catch::Approx;

#include <set>
#include <vector>

#include "vrp/parallel/rng_stream.hpp"

TEST_CASE("keyed streams are reproducible per key") {
  const vrp::StreamKey key = vrp::make_key(20261130, 1, 7, 3, 2);

  vrp::KeyedRng a(key);
  vrp::KeyedRng b(key);
  for (int i = 0; i < 200; ++i) REQUIRE(a.uniform() == Approx(b.uniform()).margin(0.0));

  // The same key reached twice from scratch must give the same draws: no hidden global state.
  vrp::KeyedRng again(key);
  vrp::KeyedRng fresh(key);
  REQUIRE(again.uniform() == Approx(fresh.uniform()).margin(0.0));
}

TEST_CASE("different keys give different streams") {
  std::set<double> first_draws;
  for (std::uint32_t stage = 1; stage <= 3; ++stage) {
    for (std::uint32_t generation = 1; generation <= 40; ++generation) {
      for (std::uint32_t individual = 0; individual < 4; ++individual) {
        vrp::KeyedRng rng(vrp::make_key(20261130, stage, generation, individual, 1));
        first_draws.insert(rng.uniform());
      }
    }
  }
  REQUIRE(first_draws.size() == 3u * 40u * 4u);   // no key collisions in the sampled space
}

TEST_CASE("draws do not depend on the order they are taken in") {
  // A shared generator chain would produce different values if the loop order changed. Keyed streams
  // cannot: each (key) has its own value, and this is what makes the later TBB backend safe.
  std::vector<double> forward(100);
  std::vector<double> reverse(100);
  for (int i = 0; i < 100; ++i) forward[static_cast<std::size_t>(i)] =
      vrp::KeyedRng(vrp::make_key(7, 2, 11, static_cast<std::uint32_t>(i), 3)).uniform();
  for (int i = 99; i >= 0; --i) reverse[static_cast<std::size_t>(i)] =
      vrp::KeyedRng(vrp::make_key(7, 2, 11, static_cast<std::uint32_t>(i), 3)).uniform();
  REQUIRE(forward == reverse);
}

TEST_CASE("keyed_index stays in range and is stable") {
  std::vector<int> seen(12, 0);
  for (int i = 0; i < 4000; ++i) {
    const int value = vrp::keyed_index(vrp::make_key(42, 1, 3, static_cast<std::uint32_t>(i), 2), 12);
    REQUIRE(value >= 0);
    REQUIRE(value < 12);
    seen[static_cast<std::size_t>(value)] += 1;
    REQUIRE(value == vrp::keyed_index(vrp::make_key(42, 1, 3, static_cast<std::uint32_t>(i), 2), 12));
  }
  // A degenerate generator that always returned the same index would pass the checks above but not this.
  for (const int count : seen) REQUIRE(count > 100);
}

TEST_CASE("uniform and bernoulli behave over a large sample") {
  vrp::KeyedRng rng(vrp::make_key(11, 1, 1, 1, 1));
  int hits = 0;
  for (int i = 0; i < 100000; ++i) {
    const double u = rng.uniform();
    REQUIRE(u >= 0.0);
    REQUIRE(u < 1.0);
    if (u < 0.1) ++hits;
  }
  REQUIRE(hits > 9000);
  REQUIRE(hits < 11000);

  vrp::KeyedRng bern(vrp::make_key(11, 1, 1, 2, 1));
  int true_count = 0;
  for (int i = 0; i < 100000; ++i) true_count += bern.bernoulli(0.25) ? 1 : 0;
  REQUIRE(true_count > 24000);
  REQUIRE(true_count < 26000);
}

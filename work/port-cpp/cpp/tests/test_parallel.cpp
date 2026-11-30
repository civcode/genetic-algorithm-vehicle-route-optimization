#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "vrp/parallel/execution.hpp"

TEST_CASE("reduce_sum is backend-independent for the same chunk layout") {
  std::vector<double> values(10000);
  for (std::size_t i = 0; i < values.size(); ++i) values[i] = 1.0 / static_cast<double>(i + 1);

  const double seq = vrp::reduce_sum(values, vrp::ExecutionPolicy::Sequential);
  const double par = vrp::reduce_sum(values, vrp::ExecutionPolicy::Tbb);
  REQUIRE(seq == par);  // exact equality: determinism is part of the contract
}

TEST_CASE("reduce_sum edge cases") {
  const std::vector<double> empty;
  REQUIRE(vrp::reduce_sum(empty, vrp::ExecutionPolicy::Sequential) == 0.0);
  REQUIRE(vrp::reduce_sum({1, 2, 3, 4, 5}, vrp::ExecutionPolicy::Sequential) == 15.0);
  REQUIRE(vrp::chunk_size(10) == 10);
  REQUIRE(vrp::chunk_size(100000) == 4096);
}

TEST_CASE("policy resolution honours the compiled backend") {
  if (vrp::tbb_backend_available()) {
    REQUIRE(vrp::resolve_policy(vrp::ExecutionPolicy::Tbb) == vrp::ExecutionPolicy::Tbb);
  } else {
    REQUIRE(vrp::resolve_policy(vrp::ExecutionPolicy::Tbb) == vrp::ExecutionPolicy::Sequential);
  }
}

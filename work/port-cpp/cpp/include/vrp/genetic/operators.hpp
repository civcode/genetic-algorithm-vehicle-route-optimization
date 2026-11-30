#pragma once

#include <vector>

#include "vrp/core/types.hpp"
#include "vrp/genetic/ga_config.hpp"
#include "vrp/parallel/rng_stream.hpp"

namespace vrp {

// Roulette selection on inverse cost, as in ga_solver_V5.m: prob(i) = (obj(i)/sum(obj))^-1, normalised,
// then the cumulative table is searched with a uniform draw. Indices are returned in draw order.
std::vector<int> roulette_select(const std::vector<double>& objective, double crossover_rate, KeyedRng& rng,
                                 std::vector<double>* cumulative_out = nullptr);

// Two sorted cut points, segment exchange, order-preserving refill from the own parent.
// Reproduces ga_solver_V5.m index arithmetic exactly (cut points ceil(1 + rand*(n-2)), 1-based).
std::vector<std::vector<NodeId>> crossover(const std::vector<NodeId>& parent1, const std::vector<NodeId>& parent2,
                                           KeyedRng& rng);

// Per-position Bernoulli swap against a random position, applied in ascending position order like the
// archived loop. Returns true when at least one swap happened.
bool swap_mutation(std::vector<NodeId>& order, double rate, KeyedRng& rng);

// Single Bernoulli test, then reverse the closed interval between two random indices.
bool inversion_mutation(std::vector<NodeId>& order, double rate, KeyedRng& rng);

// Nearest-neighbour tour over the given store subset (populationInitMode 'NearestNeighbour').
std::vector<NodeId> nearest_neighbour_tour(const std::vector<NodeId>& stores, int start_index,
                                           const std::vector<std::vector<NodeId>>& nearest);

// Random permutation of the store list (populationInitMode 'RandomPermutation'). The returned genes
// are store ids, never positions: stage 3 optimises a single trip, whose store set is a subset.
std::vector<NodeId> random_permutation(const std::vector<NodeId>& stores, KeyedRng& rng);

}  // namespace vrp

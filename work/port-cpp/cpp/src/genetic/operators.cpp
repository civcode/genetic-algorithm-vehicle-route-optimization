#include "vrp/genetic/operators.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace vrp {

std::vector<int> roulette_select(const std::vector<double>& objective, double crossover_rate, KeyedRng& rng,
                                 std::vector<double>* cumulative_out) {
  const int population = static_cast<int>(objective.size());
  double sum = 0.0;
  for (const double value : objective) sum += value;

  std::vector<double> probability(static_cast<std::size_t>(population), 0.0);
  if (sum > 0.0) {
    double norm = 0.0;
    for (int i = 0; i < population; ++i) {
      const double individual = objective[static_cast<std::size_t>(i)] / sum;
      probability[static_cast<std::size_t>(i)] = individual > 0.0 ? 1.0 / individual : 0.0;
      norm += probability[static_cast<std::size_t>(i)];
    }
    if (norm > 0.0) {
      for (double& value : probability) value /= norm;
    }
  }

  std::vector<double> cumulative(static_cast<std::size_t>(population), 0.0);
  double running = 0.0;
  for (int i = 0; i < population; ++i) {
    running += probability[static_cast<std::size_t>(i)];
    cumulative[static_cast<std::size_t>(i)] = running;
  }
  if (!cumulative.empty()) cumulative.back() = 1.0;   // guards against rounding shortfalls
  if (cumulative_out != nullptr) *cumulative_out = cumulative;

  std::vector<int> selected;
  for (int i = 0; i < population; ++i) {
    if (!rng.bernoulli(crossover_rate)) continue;
    const double draw = rng.uniform();
    const auto it = std::lower_bound(cumulative.begin(), cumulative.end(), draw);
    const int index = static_cast<int>(std::min<std::size_t>(static_cast<std::size_t>(population) - 1,
                                                             static_cast<std::size_t>(it - cumulative.begin())));
    selected.push_back(index);
  }
  if (selected.size() % 2 == 1) selected.pop_back();   // archived: drop the last parent to make it even
  return selected;
}

std::vector<std::vector<NodeId>> crossover(const std::vector<NodeId>& parent1, const std::vector<NodeId>& parent2,
                                           KeyedRng& rng) {
  const int n = static_cast<int>(parent1.size());
  if (n < 3) return {parent1, parent2};

  // MATLAB: XO = ceil(1 + rand(k,2) * (n-2)) in 1-based positions, then pos = sort(XO(k,:)).
  auto cut = [&](void*) -> int {
    const double draw = rng.uniform();
    int one_based = static_cast<int>(std::ceil(1.0 + draw * static_cast<double>(n - 2)));
    if (one_based < 1) one_based = 1;
    if (one_based > n - 1) one_based = n - 1;
    return one_based;
  };
  const int cut_a = cut(nullptr);
  const int cut_b = cut(nullptr);
  const int pos1 = std::min(cut_a, cut_b) - 1;   // 0-based inclusive
  const int pos2 = std::max(cut_a, cut_b) - 1;

  // Stage 3 optimises single trips, so store ids are a subset and not contiguous: membership is
  // tracked by node id, not by position.
  NodeId max_store = 0;
  for (const NodeId value : parent1) max_store = std::max(max_store, value);
  for (const NodeId value : parent2) max_store = std::max(max_store, value);

  const auto build_child = [&](const std::vector<NodeId>& own, const std::vector<NodeId>& other) {
    std::vector<NodeId> child(static_cast<std::size_t>(n), -1);
    std::vector<char> used(static_cast<std::size_t>(max_store) + 1, 0);
    for (int i = pos1; i <= pos2; ++i) {
      child[static_cast<std::size_t>(i)] = other[static_cast<std::size_t>(i)];
      used[static_cast<std::size_t>(other[static_cast<std::size_t>(i)])] = 1;
    }

    // Refill order of the archived loop: positions pos2+1..n (1-based pos(2)+1:n), then 1..pos(2).
    std::vector<NodeId> buffer;
    buffer.reserve(static_cast<std::size_t>(n));
    for (int j = pos2 + 1; j < n; ++j) {
      const NodeId value = own[static_cast<std::size_t>(j)];
      if (!used[static_cast<std::size_t>(value)]) buffer.push_back(value);
    }
    for (int j = 0; j <= pos2; ++j) {
      const NodeId value = own[static_cast<std::size_t>(j)];
      if (!used[static_cast<std::size_t>(value)]) buffer.push_back(value);
    }

    const int tail_slots = n - 1 - pos2;   // positions pos2+1..n-1 (0-based)
    const int head_slots = pos1;           // positions 0..pos1-1
    if (static_cast<int>(buffer.size()) < tail_slots + head_slots) return own;   // defensive

    std::size_t cursor = 0;
    for (int k = 0; k < tail_slots; ++k, ++cursor) child[static_cast<std::size_t>(pos2 + 1 + k)] = buffer[cursor];
    for (int k = 0; k < head_slots; ++k, ++cursor) child[static_cast<std::size_t>(k)] = buffer[cursor];
    return child;
  };

  return {build_child(parent1, parent2), build_child(parent2, parent1)};
}

bool swap_mutation(std::vector<NodeId>& order, double rate, KeyedRng& rng) {
  const int n = static_cast<int>(order.size());
  if (n < 2 || rate <= 0.0) return false;

  std::vector<int> positions;
  for (int i = 0; i < n; ++i) {
    if (rng.bernoulli(rate)) positions.push_back(i);
  }
  if (positions.empty()) return false;

  // MATLAB draws all partner positions first, then applies the swaps in order.
  std::vector<int> partners;
  partners.reserve(positions.size());
  for (std::size_t k = 0; k < positions.size(); ++k) {
    const double draw = rng.uniform();
    int one_based = static_cast<int>(std::ceil(1.0 + draw * static_cast<double>(n - 1)));
    if (one_based < 1) one_based = 1;
    if (one_based > n) one_based = n;
    partners.push_back(one_based - 1);
  }

  for (std::size_t k = 0; k < positions.size(); ++k) {
    const int a = positions[k];
    const int b = partners[k];
    const NodeId value_a = order[static_cast<std::size_t>(a)];
    const NodeId value_b = order[static_cast<std::size_t>(b)];
    order[static_cast<std::size_t>(a)] = value_b;
    order[static_cast<std::size_t>(b)] = value_a;
  }
  return true;
}

bool inversion_mutation(std::vector<NodeId>& order, double rate, KeyedRng& rng) {
  const int n = static_cast<int>(order.size());
  if (n < 2 || rate <= 0.0) return false;
  if (!rng.bernoulli(rate)) return false;

  auto index = [&]() {
    const double draw = rng.uniform();
    int one_based = static_cast<int>(std::ceil(draw * static_cast<double>(n)));
    if (one_based < 1) one_based = 1;
    if (one_based > n) one_based = n;
    return one_based - 1;
  };
  const int a = index();
  const int b = index();
  const int low = std::min(a, b);
  const int high = std::max(a, b);
  std::reverse(order.begin() + low, order.begin() + high + 1);
  return true;
}

std::vector<NodeId> nearest_neighbour_tour(const std::vector<NodeId>& stores, int start_index,
                                           const std::vector<std::vector<NodeId>>& nearest) {
  // Membership is by node id: the neighbour rows come from the full matrix and therefore contain the
  // depot and stores outside the subset a stage-3 trip optimises. Indexing "visited" by position
  // instead would let the depot leak into a tour.
  NodeId max_id = 0;
  for (const NodeId store : stores) max_id = std::max(max_id, store);
  for (const auto& row : nearest) {
    for (const NodeId candidate : row) max_id = std::max(max_id, candidate);
  }

  std::vector<char> in_store(static_cast<std::size_t>(max_id) + 1, 0);
  for (const NodeId store : stores) in_store[static_cast<std::size_t>(store)] = 1;
  std::vector<char> visited(static_cast<std::size_t>(max_id) + 1, 0);

  std::vector<NodeId> tour;
  tour.reserve(stores.size());
  if (stores.empty()) return tour;

  const NodeId start = stores[static_cast<std::size_t>(start_index % static_cast<int>(stores.size()))];
  tour.push_back(start);
  visited[static_cast<std::size_t>(start)] = 1;

  for (std::size_t step = 1; step < stores.size(); ++step) {
    const NodeId current = tour.back();
    bool placed = false;
    if (static_cast<std::size_t>(current) < nearest.size()) {
      for (const NodeId candidate : nearest[static_cast<std::size_t>(current)]) {
        if (candidate >= 0 && static_cast<std::size_t>(candidate) < in_store.size() &&
            in_store[static_cast<std::size_t>(candidate)] && !visited[static_cast<std::size_t>(candidate)]) {
          tour.push_back(candidate);
          visited[static_cast<std::size_t>(candidate)] = 1;
          placed = true;
          break;
        }
      }
    }
    if (!placed) {
      for (const NodeId candidate : stores) {
        if (!visited[static_cast<std::size_t>(candidate)]) {
          tour.push_back(candidate);
          visited[static_cast<std::size_t>(candidate)] = 1;
          placed = true;
          break;
        }
      }
    }
  }
  return tour;
}

std::vector<NodeId> random_permutation(const std::vector<NodeId>& stores, KeyedRng& rng) {
  // MATLAB pattern [B, IX] = sort(rand(n,1)): the store order is the ascending order of n uniform
  // draws. Drawing the values from the keyed stream and sorting them reproduces that distribution.
  std::vector<std::pair<double, int>> keyed;
  keyed.reserve(stores.size());
  for (std::size_t i = 0; i < stores.size(); ++i) keyed.emplace_back(rng.uniform(), static_cast<int>(i));
  std::stable_sort(keyed.begin(), keyed.end(),
                   [](const std::pair<double, int>& a, const std::pair<double, int>& b) {
                     if (a.first != b.first) return a.first < b.first;
                     return a.second < b.second;
                   });
  std::vector<NodeId> order;
  order.reserve(stores.size());
  for (const auto& entry : keyed) order.push_back(stores[static_cast<std::size_t>(entry.second)]);
  return order;
}

}  // namespace vrp

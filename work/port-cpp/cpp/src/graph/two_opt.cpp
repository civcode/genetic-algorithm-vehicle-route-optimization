#include "vrp/graph/two_opt.hpp"

#include "vrp/graph/tour.hpp"

#include <algorithm>
#include <utility>

namespace vrp {

NeighbourIndex build_neighbour_index(const DistanceMatrix& dist) {
  NeighbourIndex index;
  const std::size_t n = dist.size();
  index.distance.resize(n);
  index.node.resize(n);
  for (std::size_t city = 0; city < n; ++city) {
    std::vector<std::pair<double, NodeId>> column;
    column.reserve(n);
    for (std::size_t other = 0; other < n; ++other) {
      column.emplace_back(dist.at(static_cast<NodeId>(city), static_cast<NodeId>(other)),
                          static_cast<NodeId>(other));
    }
    // MATLAB sort() is stable in value order, so ties keep the lower node id.
    std::stable_sort(column.begin(), column.end(),
                     [](const std::pair<double, NodeId>& a, const std::pair<double, NodeId>& b) {
                       if (a.first != b.first) return a.first < b.first;
                       return a.second < b.second;
                     });
    // drop the self entry (the archived code took B(2:end) / IX(2:end))
    for (std::size_t k = 1; k < column.size(); ++k) {
      index.distance[city].push_back(column[k].first);
      index.node[city].push_back(column[k].second);
    }
  }
  return index;
}

TwoOptResult two_opt_search(const std::vector<NodeId>& tour, double tour_length_px, const DistanceMatrix& dist,
                            const NeighbourIndex& neighbours, int neighbours_to_check) {
  TwoOptResult result;
  result.tour = tour;
  result.length_px = tour_length_px;

  const int cities = static_cast<int>(tour.size());
  if (cities < 3 || neighbours_to_check <= 0) {
    result.passes = 0;
    return result;
  }

  double buffer_distance = tour_length_px + 1.0;
  bool flipped = false;
  int passes = 0;

  do {
    if (result.length_px >= buffer_distance && !flipped) {
      std::reverse(result.tour.begin(), result.tour.end());
      flipped = true;
    }

    buffer_distance = result.length_px;

    for (int t1 = 0; t1 < cities - 1; ++t1) {
      const int t2 = t1 + 1;
      const NodeId city1 = result.tour[static_cast<std::size_t>(t1)];
      const NodeId city2 = result.tour[static_cast<std::size_t>(t2)];
      const double edge_distance = dist.at(city1, city2);

      // position of each city inside the current tour
      std::vector<int> position(dist.size(), -1);
      for (int i = 0; i < cities; ++i) position[static_cast<std::size_t>(result.tour[static_cast<std::size_t>(i)])] = i;

      const std::vector<double>& candidate_distance = neighbours.distance[static_cast<std::size_t>(city2)];
      const std::vector<NodeId>& candidate_city = neighbours.node[static_cast<std::size_t>(city2)];

      for (int count = 0; count < neighbours_to_check && count < static_cast<int>(candidate_city.size()); ++count) {
        if (!(candidate_distance[static_cast<std::size_t>(count)] < edge_distance)) break;

        const NodeId t4_city = candidate_city[static_cast<std::size_t>(count)];
        const int t4 = t4_city >= 0 && static_cast<std::size_t>(t4_city) < position.size()
                           ? position[static_cast<std::size_t>(t4_city)]
                           : -1;
        if (t4 < 0) continue;                    // candidate not on this tour (e.g. the depot)
        const int t3 = t4 + 1;
        if (t3 > cities - 1) continue;           // archived: `if t3 <= noOfCities` with 1-based indexing

        std::vector<NodeId> candidate = result.tour;
        candidate[static_cast<std::size_t>(t1)] = city1;
        candidate[static_cast<std::size_t>(t2)] = t4_city;
        candidate[static_cast<std::size_t>(t4)] = city2;
        candidate[static_cast<std::size_t>(t3)] = result.tour[static_cast<std::size_t>(t3)];

        const double candidate_length = path_length_px(dist, candidate);
        if (candidate_length < result.length_px) {
          result.tour = candidate;
          result.length_px = candidate_length;
          flipped = false;
          break;
        }
      }
    }

    ++passes;
  } while (result.length_px < buffer_distance || !flipped);

  result.passes = passes;
  result.flipped = flipped;
  return result;
}

}  // namespace vrp

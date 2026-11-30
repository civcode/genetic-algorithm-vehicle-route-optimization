#pragma once

#include <vector>

namespace vrp {

using NodeId = int;        // 0 = depot, 1..188 = stores (canonical model, concept §4.3)
using LocationId = NodeId;
using RoadNodeId = int;    // legacy 1-based road-skeleton id, kept for traceability
using Demand = double;

// The depot is always canonical index 0; nothing may assume it is last as some legacy files did.
inline constexpr NodeId kDepotId = 0;

struct Point {
    double row_px = 0.0;   // image row, not x
    double col_px = 0.0;   // image column, not y
};

struct Instance {   // a.k.a. VrpInstance (alias below)
    int node_count = 0;
    int capacity = 0;
    std::vector<Point> coords;    // size node_count, index 0 is the depot
    std::vector<double> demand;   // size node_count, depot demand is 0
};

struct Route {
    std::vector<NodeId> nodes;    // depot, stores..., depot
    double length_px = 0.0;
    double demand = 0.0;
};

// Legacy sentinel for unreachable node pairs (optPathData used -1).
inline constexpr double kUnknownDistance = -1.0;

using VrpInstance = Instance;

}  // namespace vrp

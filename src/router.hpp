#pragma once
#include <cstdint>
#include <vector>
#include "graph.hpp"

// Milestone 5 — Dijkstra (later: A*, bidirectional).

struct PathResult {
    std::vector<uint32_t> path;   // source -> target, dense indices
    double cost = -1;             // metres, -1 if unreachable
    size_t settled = 0;           // nodes popped and processed <-- the metric
};

// Lazy-deletion Dijkstra: push duplicates onto the priority_queue, discard
// stale pops via `if (d > dist[u]) continue;`.
// TODO: implement (see spec section 7 for the full sketch, including the
// std::greater min-heap comparator and the early-exit-on-dst optimization).
PathResult dijkstra(const Graph& g, uint32_t src, uint32_t dst);

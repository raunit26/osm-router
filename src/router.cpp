#include "router.hpp"
#include <limits>
#include <queue>
#include <algorithm>
using namespace std;

// Milestone 5 — Dijkstra with the lazy-deletion pattern (std::priority_queue
// has no decrease-key, so instead of updating an entry in place, we push a
// new one whenever we find a shorter distance, and discard stale pops later
// via `if (d > dist[u]) continue;`).
PathResult dijkstra(const Graph& g, uint32_t src, uint32_t dst) {
    PathResult result;

    constexpr double INF = numeric_limits<double>::infinity();
    vector<double>   dist(g.num_vertices(), INF);
    vector<uint32_t> parent(g.num_vertices(), UINT32_MAX);

    using QItem = pair<double, uint32_t>;   // (dist, vertex)
    priority_queue<QItem, vector<QItem>, greater<QItem>> pq;   // greater -> min-heap

    dist[src] = 0.0;
    pq.push({0.0, src});

    while (!pq.empty()) {
        auto [d, u] = pq.top();
        pq.pop();

        if (d > dist[u]) continue;   // stale entry, lazy deletion — skip it
        ++result.settled;

        if (u == dst) break;   // safe: Dijkstra settles in nondecreasing distance order

        for (uint32_t e = g.offsets[u]; e < g.offsets[u + 1]; ++e) {
            uint32_t v = g.edges[e].to;
            double nd = d + g.edges[e].weight;
            if (nd < dist[v]) {
                dist[v] = nd;
                parent[v] = u;
                pq.push({nd, v});
            }
        }
    }

    if (dist[dst] == INF) {
        result.cost = -1;   // unreachable — dst is in a disconnected part of the graph
        return result;
    }

    result.cost = dist[dst];

    // Reconstruct the path by walking parent[] backward from dst to src,
    // then reversing, since we built it back-to-front.
    vector<uint32_t> path;
    for (uint32_t v = dst; v != src; v = parent[v]) {
        path.push_back(v);
    }
    path.push_back(src);
    reverse(path.begin(), path.end());
    result.path = std::move(path);

    return result;
}

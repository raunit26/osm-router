#include "graph.hpp"
#include <unordered_map>
#include <cstdio>
using namespace std;

// Milestone 3 — Build the graph.
//
// Stage 1: dense indexing. Every OSM node id gets a small, sequential
// 0..n-1 index; coords[idx] then gives that vertex's location as a plain
// array lookup instead of a hash lookup.
//
// Stage 2: turn each way into directed edges. For each consecutive pair
// of refs, weight = haversine() between them; emit a->b, and (unless the
// way is oneway) also emit b->a. A segment referencing a node outside our
// downloaded bounding box (missing from osm_to_idx) is skipped, not
// crashed on — we just count how many.
//
// Stage 3: three-pass counting sort into the final CSR arrays —
// count degrees, prefix-sum into offsets, fill edges via a cursor copy
// of offsets (never mutate offsets itself, it's needed intact for reads
// afterward).

struct TempEdge { uint32_t from, to; float weight; };

Graph build_graph(const OsmData& data) {
    Graph g;

    // --- Stage 1: dense indexing ---
    unordered_map<int64_t, uint32_t> osm_to_idx;
    osm_to_idx.reserve(data.nodes.size() * 2);
    g.coords.reserve(data.nodes.size());
    for (const auto& [id, latlon] : data.nodes) {
        osm_to_idx[id] = static_cast<uint32_t>(g.coords.size());
        g.coords.push_back(latlon);
    }
    uint32_t n = static_cast<uint32_t>(g.coords.size());

    // --- Stage 2: collect directed edges (not yet in CSR form) ---
    vector<TempEdge> temp_edges;
    temp_edges.reserve(data.ways.size() * 4);   // rough guess, avoids repeated growth
    size_t refs_skipped = 0;

    for (const auto& way : data.ways) {
        for (size_t i = 0; i + 1 < way.refs.size(); ++i) {
            auto ita = osm_to_idx.find(way.refs[i]);
            auto itb = osm_to_idx.find(way.refs[i + 1]);
            if (ita == osm_to_idx.end() || itb == osm_to_idx.end()) {
                ++refs_skipped;
                continue;
            }
            uint32_t ua = ita->second, ub = itb->second;
            float w = static_cast<float>(haversine(g.coords[ua], g.coords[ub]));

            temp_edges.push_back(TempEdge{ua, ub, w});
            if (!way.oneway) {
                temp_edges.push_back(TempEdge{ub, ua, w});
            }
        }
    }

    // --- Stage 3: three-pass CSR build ---
    vector<uint32_t> degree(n, 0);
    for (const auto& e : temp_edges) ++degree[e.from];

    g.offsets.assign(n + 1, 0);
    for (uint32_t i = 0; i < n; ++i) {
        g.offsets[i + 1] = g.offsets[i] + degree[i];
    }

    g.edges.resize(temp_edges.size());
    vector<uint32_t> cursor(g.offsets.begin(), g.offsets.begin() + n);   // copy, not a reference
    for (const auto& e : temp_edges) {
        uint32_t pos = cursor[e.from]++;
        g.edges[pos] = Edge{e.to, e.weight};
    }

    (void)refs_skipped;   // kept for potential future logging; main.cpp owns summary output

    return g;
}

// Milestone 4 — nearest(): plain linear scan over every vertex. This is
// the correct call tonight (not on the hot path, called twice per run) —
// Phase 2 replaces it with a spatial grid for O(1) amortized lookups.
uint32_t nearest(const Graph& g, LatLon query) {
    uint32_t best = 0;
    double best_dist = haversine(g.coords[0], query);

    for (uint32_t i = 1; i < g.coords.size(); ++i) {
        double d = haversine(g.coords[i], query);
        if (d < best_dist) {
            best_dist = d;
            best = i;
        }
    }

    if (best_dist > 500.0) {
        printf("warning: nearest node is %.1f m from query point (%.4f,%.4f) — "
               "is it outside the loaded bounding box?\n",
               best_dist, query.lat, query.lon);
    }

    return best;
}

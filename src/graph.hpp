#pragma once
#include <cstdint>
#include <vector>
#include "geo.hpp"
#include "osm_parser.hpp"

// Milestone 3 — Build the graph.
//
// CSR (Compressed Sparse Row) adjacency: two flat arrays instead of
// vector<vector<Edge>>, for cache-friendly neighbour iteration.

struct Edge {
    uint32_t to;
    float weight;   // length in metres
};

struct Graph {
    std::vector<LatLon>   coords;    // n entries
    std::vector<uint32_t> offsets;   // n+1 entries
    std::vector<Edge>     edges;     // m entries

    // neighbours of u = edges[offsets[u] .. offsets[u+1])
    size_t num_vertices() const { return coords.size(); }
    size_t num_edges()    const { return edges.size(); }
};

// Converts sparse OSM ids + ways into a dense CSR graph.
// TODO: implement (see spec section 5 — dense indexing, then the
// three-pass counting-sort CSR build: count / prefix / fill).
Graph build_graph(const OsmData& data);

// Milestone 4 — Nearest node lookup.
// Linear scan is the correct call tonight — not on the hot path.
// TODO: implement.
uint32_t nearest(const Graph& g, LatLon query);

#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include "graph.hpp"

// Milestone 6 — SVG output.
//
// Equirectangular projection with cosine latitude correction:
//   kx = cos(lat0)  (longitude compression factor)
//   x  = (lon - min_lon) * kx
//   y  = (max_lat - lat)                 // flip: SVG y grows downward
// then scale both by (target_width / x_extent) and translate.
//
// Draw order: background edges (skip if > 60k edges), then the route
// polyline, then start/end circles.

// TODO: implement.
void write_svg(const std::string& path, const Graph& g,
                const std::vector<uint32_t>& route, int width_px = 1600);

#include "svg_writer.hpp"
#include <fstream>
#include <cmath>
#include <algorithm>
#include "geo.hpp"

// Milestone 6 — SVG output.
//
// 1. Compute a bounding box over whatever we're actually going to draw —
//    the whole graph if we're drawing the background, otherwise just the
//    route (no point sizing the canvas to a 15km city if we're only
//    drawing a 9km line through the middle of it).
// 2. Project lat/lon -> pixel x/y with an equirectangular projection and
//    a cosine latitude correction, so the map isn't stretched sideways.
// 3. Draw background edges (unless there are more than 60k — SVG chokes
//    above that; Phase 2 uses a PPM/Bresenham writer instead for that case).
// 4. Draw the route as a single polyline, then start/end circles on top.
void write_svg(const std::string& path, const Graph& g,
                const std::vector<uint32_t>& route, int width_px) {
    bool draw_background = g.num_edges() <= 60000;

    double min_lat = 90.0, max_lat = -90.0, min_lon = 180.0, max_lon = -180.0;
    auto expand = [&](const LatLon& p) {
        min_lat = std::min(min_lat, p.lat);
        max_lat = std::max(max_lat, p.lat);
        min_lon = std::min(min_lon, p.lon);
        max_lon = std::max(max_lon, p.lon);
    };

    if (draw_background) {
        for (const auto& c : g.coords) expand(c);
    } else {
        for (uint32_t idx : route) expand(g.coords[idx]);
    }
    if (route.empty() && !draw_background) {
        // nothing to size the canvas by — fall back to a 1x1 degree box
        // around the origin so we still emit valid (if empty-looking) SVG
        min_lat = 0; max_lat = 1; min_lon = 0; max_lon = 1;
    }

    double lat0 = (min_lat + max_lat) / 2.0;
    double kx = std::cos(lat0 * DEG2RAD);

    double x_extent = std::max((max_lon - min_lon) * kx, 1e-9);
    double y_extent = std::max(max_lat - min_lat, 1e-9);

    const double margin = 20.0;
    double scale = (width_px - 2 * margin) / x_extent;
    int height_px = static_cast<int>(y_extent * scale + 2 * margin);

    auto project = [&](const LatLon& p) {
        double x = (p.lon - min_lon) * kx * scale + margin;
        double y = (max_lat - p.lat) * scale + margin;   // flip: SVG y grows downward
        return std::pair<double, double>{x, y};
    };

    std::ofstream out(path);
    out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << width_px
        << "\" height=\"" << height_px
        << "\" viewBox=\"0 0 " << width_px << " " << height_px << "\""
        << " style=\"width:100%;height:auto;display:block;\">\n";
    out << "<rect width=\"100%\" height=\"100%\" fill=\"white\"/>\n";

    if (draw_background) {
        for (uint32_t u = 0; u < g.num_vertices(); ++u) {
            for (uint32_t e = g.offsets[u]; e < g.offsets[u + 1]; ++e) {
                auto [x1, y1] = project(g.coords[u]);
                auto [x2, y2] = project(g.coords[g.edges[e].to]);
                out << "<line x1=\"" << x1 << "\" y1=\"" << y1
                    << "\" x2=\"" << x2 << "\" y2=\"" << y2
                    << "\" stroke=\"#ddd\" stroke-width=\"0.5\"/>\n";
            }
        }
    }

    if (!route.empty()) {
        out << "<polyline points=\"";
        for (uint32_t idx : route) {
            auto [x, y] = project(g.coords[idx]);
            out << x << "," << y << " ";
        }
        out << "\" fill=\"none\" stroke=\"#e63946\" stroke-width=\"3\"/>\n";

        auto [sx, sy] = project(g.coords[route.front()]);
        auto [ex, ey] = project(g.coords[route.back()]);
        out << "<circle cx=\"" << sx << "\" cy=\"" << sy << "\" r=\"5\" fill=\"#2a9d54\"/>\n";
        out << "<circle cx=\"" << ex << "\" cy=\"" << ey << "\" r=\"5\" fill=\"#1d6fd8\"/>\n";
    }

    out << "</svg>\n";
}

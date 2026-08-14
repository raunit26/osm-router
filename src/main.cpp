// Milestone 7 — CLI + timing.
//
// Usage:
//   ./router --data data/noida.osm --from LAT,LON --to LAT,LON [--out route.svg]

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <chrono>
#include <string>
#include "geo.hpp"
#include "osm_parser.hpp"
#include "graph.hpp"
#include "router.hpp"
#include "svg_writer.hpp"

static LatLon parse_latlon(const std::string& s) {
    size_t comma = s.find(',');
    double lat = std::strtod(s.substr(0, comma).c_str(), nullptr);
    double lon = std::strtod(s.substr(comma + 1).c_str(), nullptr);
    return LatLon{lat, lon};
}

int main(int argc, char** argv) {
    std::string data_path, out_path = "route.svg";
    LatLon from{}, to{};
    bool have_data = false, have_from = false, have_to = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--data") == 0 && i + 1 < argc) {
            data_path = argv[++i];
            have_data = true;
        } else if (std::strcmp(argv[i], "--from") == 0 && i + 1 < argc) {
            from = parse_latlon(argv[++i]);
            have_from = true;
        } else if (std::strcmp(argv[i], "--to") == 0 && i + 1 < argc) {
            to = parse_latlon(argv[++i]);
            have_to = true;
        } else if (std::strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        }
    }

    if (!have_data || !have_from || !have_to) {
        std::fprintf(stderr,
            "usage: %s --data FILE --from LAT,LON --to LAT,LON [--out route.svg]\n",
            argv[0]);
        return 1;
    }

    using clock = std::chrono::steady_clock;

    // --- parse ---
    auto t0 = clock::now();
    OsmData data = parse_osm(data_path);
    auto t1 = clock::now();
    double parse_s = std::chrono::duration<double>(t1 - t0).count();
    std::printf("parse:        %.2f s   (%zu nodes, %zu ways)\n",
                parse_s, data.nodes.size(), data.ways.size());

    // --- build graph ---
    Graph g = build_graph(data);
    auto t2 = clock::now();
    double build_s = std::chrono::duration<double>(t2 - t1).count();
    std::printf("build graph:  %.2f s   (%zu vertices, %zu edges)\n",
                build_s, g.num_vertices(), g.num_edges());

    // --- nearest x2 ---
    uint32_t src = nearest(g, from);
    uint32_t dst = nearest(g, to);
    auto t3 = clock::now();
    double nearest_s = std::chrono::duration<double>(t3 - t2).count();
    std::printf("nearest x2:   %.3f s\n", nearest_s);

    // --- dijkstra ---
    PathResult result = dijkstra(g, src, dst);
    auto t4 = clock::now();
    double dijkstra_s = std::chrono::duration<double>(t4 - t3).count();

    if (result.cost < 0) {
        std::printf("dijkstra:     %.3f s  (%zu settled, UNREACHABLE)\n",
                    dijkstra_s, result.settled);
        std::fprintf(stderr, "No route found between the given points "
                              "(they may be in disconnected parts of the graph).\n");
        return 1;
    }

    std::printf("dijkstra:     %.3f s  (%zu settled, %.0f m)\n",
                dijkstra_s, result.settled, result.cost);

    // --- svg ---
    write_svg(out_path, g, result.path);
    auto t5 = clock::now();
    double svg_s = std::chrono::duration<double>(t5 - t4).count();
    std::printf("svg:          %.3f s\n", svg_s);

    std::printf("\nRoute found: %.0f m, settled %zu nodes in %.0f ms\n",
                result.cost, result.settled, dijkstra_s * 1000.0);
    std::printf("Wrote %s\n", out_path.c_str());

    return 0;
}

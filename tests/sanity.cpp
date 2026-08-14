// tests/sanity.cpp — milestone checks.
//
// Not wired into CMakeLists.txt yet (spec doesn't add a test target to the
// build tonight). Compile ad hoc when you want it, e.g.:
//   clang++ -std=c++17 -Isrc tests/sanity.cpp src/osm_parser.cpp \
//     src/graph.cpp src/router.cpp -o build_tests/sanity
//
// Checklist to assert here as milestones complete (see spec section 11):
//   [ ] haversine matches a known distance to within 0.5%
//   [ ] parse_osm counts are plausible (100k+ nodes, 20k+ ways)
//   [ ] edge count ~= 2-2.5x vertex count
//   [ ] every consecutive pair in a Dijkstra path is a real edge
//   [ ] route cost >= straight-line distance
//   [ ] route cost within ~30% of a known Google Maps figure
//   [ ] routing to an unreachable node returns cleanly (cost == -1), no crash
//   [ ] routing a node to itself returns cost 0, path length 1

#include <cassert>
#include <cstdio>
#include "../src/geo.hpp"
#include "../src/osm_parser.hpp"
#include "../src/graph.hpp"
#include "../src/router.hpp"

int main() {
    // TODO: implement checks above as each milestone lands.
    printf("sanity: no checks implemented yet\n");
    return 0;
}

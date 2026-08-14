#include "osm_parser.hpp"
#include <fstream>
#include <charconv>
#include <algorithm>
#include <cstdlib>

// Milestone 2 — OSM parser implementation.
//
// Returns the value of key="..." in `line`, or an empty string_view if
// `key` doesn't appear as an attribute. We search for occurrences of the
// bare key first, then check that each one is actually followed by ="
// (the search loops instead of just checking the first match, because a
// key name could in principle appear as a substring somewhere earlier in
// the line, e.g. inside another attribute's value).
std::string_view attr(std::string_view line, std::string_view key) {
    size_t pos = line.find(key);
    while (pos != std::string_view::npos) {
        size_t after = pos + key.size();
        if (after + 1 < line.size() && line[after] == '=' && line[after + 1] == '"') {
            size_t start = after + 2;
            size_t end = line.find('"', start);
            if (end == std::string_view::npos) return {};
            return line.substr(start, end - start);
        }
        pos = line.find(key, pos + 1);
    }
    return {};
}

// Parses a decimal integer from a string_view, no allocation.
static int64_t parse_i64(std::string_view sv) {
    int64_t value = 0;
    std::from_chars(sv.data(), sv.data() + sv.size(), value);
    return value;
}

// Parses a floating-point number from a string_view. std::from_chars for
// floating-point types isn't implemented in Apple's libc++ yet, so we fall
// back to strtod — safe here because `sv` always points into a
// null-terminated std::string (`line`), and strtod naturally stops
// consuming at the closing quote, which isn't a valid numeric character.
static double parse_f64(std::string_view sv) {
    return std::strtod(sv.data(), nullptr);
}

OsmData parse_osm(const std::string& path) {
    OsmData data;

    std::ifstream in(path);
    std::string line;

    bool in_way = false;
    bool reverse_refs = false;   // set when we see oneway="-1"
    RawWay current_way;

    while (std::getline(in, line)) {
        if (line.find("<node ") != std::string::npos) {
            auto id_sv  = attr(line, "id");
            auto lat_sv = attr(line, "lat");
            auto lon_sv = attr(line, "lon");
            if (id_sv.empty() || lat_sv.empty() || lon_sv.empty()) continue;

            int64_t id  = parse_i64(id_sv);
            double  lat = parse_f64(lat_sv);
            double  lon = parse_f64(lon_sv);
            data.nodes[id] = LatLon{lat, lon};

        } else if (line.find("<way") != std::string::npos) {
            current_way = RawWay{};
            in_way = true;
            reverse_refs = false;

        } else if (in_way && line.find("<nd ") != std::string::npos) {
            auto ref_sv = attr(line, "ref");
            if (ref_sv.empty()) continue;
            current_way.refs.push_back(parse_i64(ref_sv));

        } else if (in_way && line.find("<tag ") != std::string::npos) {
            auto k = attr(line, "k");
            auto v = attr(line, "v");

            if (k == "highway") {
                for (size_t i = 1; i < sizeof(ROAD_TYPES) / sizeof(ROAD_TYPES[0]); ++i) {
                    if (v == ROAD_TYPES[i]) {
                        current_way.road_class = static_cast<uint8_t>(i);
                        break;
                    }
                }
            } else if (k == "oneway") {
                if (v == "yes" || v == "true" || v == "1") {
                    current_way.oneway = true;
                } else if (v == "-1") {
                    current_way.oneway = true;
                    reverse_refs = true;   // way is one-way against its node order
                }
            }

        } else if (in_way && line.find("</way>") != std::string::npos) {
            if (reverse_refs) {
                std::reverse(current_way.refs.begin(), current_way.refs.end());
            }
            if (current_way.road_class != 0 && current_way.refs.size() >= 2) {
                data.ways.push_back(std::move(current_way));
            }
            in_way = false;
        }
    }

    return data;
}

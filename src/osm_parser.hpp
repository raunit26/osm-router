#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include "geo.hpp"

// Milestone 2 — OSM parser.
//
// NOTE: This is meant to be a line-oriented scanner, not a general XML parser.
// It relies on Overpass emitting one element per line with double-quoted
// attributes. That holds for our input; it would break on arbitrary
// hand-written OSM XML. Swapping in a real parser is isolated to this file.
// TODO: write that note (or your own) at the top once you've made the
// tradeoff explicit for yourself.

struct RawWay {
    std::vector<int64_t> refs;   // OSM node ids, in order
    bool oneway = false;
    uint8_t road_class = 0;      // index into a highway-type table
};

struct OsmData {
    std::unordered_map<int64_t, LatLon> nodes;
    std::vector<RawWay> ways;
};

// index 0 = "not a road we care about"
static const char* ROAD_TYPES[] = {
    "", "motorway", "trunk", "primary", "secondary", "tertiary",
    "unclassified", "residential", "living_street",
    "motorway_link", "trunk_link", "primary_link", "secondary_link", "tertiary_link"
};

// Returns the value of key="..." in `line`, or empty string_view if absent.
// TODO: implement.
std::string_view attr(std::string_view line, std::string_view key);

// Parses an Overpass-exported .osm XML file into nodes + ways.
// TODO: implement (see spec section 4 for the parse-loop sketch).
OsmData parse_osm(const std::string& path);

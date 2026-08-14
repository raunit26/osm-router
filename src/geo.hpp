#pragma once
#include <cmath>

// Milestone 1 — Geo utilities.
// TODO: verify against a known distance before moving on (see spec section 3).

struct LatLon {
    double lat, lon;
};

constexpr double EARTH_R = 6371000.0;   // metres
constexpr double DEG2RAD = 3.14159265358979323846 / 180.0;

// Great-circle distance between two points, in metres.
inline double haversine(LatLon a, LatLon b) {
    double p1 = a.lat * DEG2RAD, p2 = b.lat * DEG2RAD;   // latitudes, in radians
    double dp = (b.lat - a.lat) * DEG2RAD;               // delta latitude
    double dl = (b.lon - a.lon) * DEG2RAD;               // delta longitude
    double h = std::sin(dp / 2) * std::sin(dp / 2)
             + std::cos(p1) * std::cos(p2) * std::sin(dl / 2) * std::sin(dl / 2);
    return 2.0 * EARTH_R * std::asin(std::sqrt(h));
}


# osm-router

A from-scratch OpenStreetMap route planner in C++17. Give it real road-network
data for a city, two coordinates, and it parses the map, builds a routing
graph, runs Dijkstra, and writes the shortest route as an SVG — with a phase
timing breakdown printed to the terminal.

Zero third-party dependencies: no libosmium, no Boost, no external routing
engine. Just the C++ standard library (and Python's standard library for the
optional local UI).

```
$ ./build/router --data data/noida.osm --from 28.5700,77.3260 --to 28.6270,77.3720
parse:        1.82 s   (184,203 nodes, 31,447 ways)
build graph:  0.09 s   (184,203 vertices, 402,118 edges)
nearest x2:   0.004 s
dijkstra:     0.087 s  (41,203 settled, 8412 m)
svg:          0.01 s

Route found: 8412 m, settled 41203 nodes in 87 ms
Wrote route.svg
```

## How it works

1. **Parse** — `src/osm_parser.*` reads an OSM XML extract (`.osm`), pulling
   out nodes and `highway`-tagged ways.
2. **Build graph** — `src/graph.*` turns ways into a directed weighted graph;
   edge weights come from `src/geo.hpp`'s haversine distance between
   consecutive nodes.
3. **Route** — `src/router.*` snaps the given lat/lon pairs to their nearest
   graph vertices and runs Dijkstra between them.
4. **Render** — `src/svg_writer.*` writes the resulting path to an SVG file.

`src/main.cpp` wires these together as a CLI and times each phase.

## Build

Requires CMake 3.16+ and a C++17 compiler (clang++ on macOS).

```
mkdir build && cd build
cmake ..
make
```

Produces `build/router`.

## Get map data

`fetch_data.sh` pulls a road network extract for a bounding box from the
[Overpass API](https://overpass-api.de) (no API key needed):

```
./fetch_data.sh <minLat> <minLon> <maxLat> <maxLon> data/city.osm
```

`data/` and `build/` are gitignored — bring your own extract.

## Run

```
./build/router --data data/city.osm --from LAT,LON --to LAT,LON [--out route.svg]
```

## Local web UI

`ui/server.py` is a dependency-free wrapper around the compiled binary: it
serves a small routing form in the browser, shells out to `./build/router`
per request, and returns the SVG plus timings.

```
python3 ui/server.py
# open http://127.0.0.1:8765
```

It ships with a preset list of locations around Noida, India, matched to the
sample `data/noida.osm` extract — swap `ui/server.py`'s `LOCATIONS` list and
`DATA_FILE` path for your own city's data.

## Project layout

```
osm-router/
├── CMakeLists.txt
├── fetch_data.sh        # Overpass API extract downloader
├── src/
│   ├── main.cpp          # CLI entry point + phase timing
│   ├── geo.hpp            # haversine distance
│   ├── osm_parser.*       # OSM XML → nodes/ways
│   ├── graph.*             # ways → directed weighted graph
│   ├── router.*             # nearest-node snap + Dijkstra
│   └── svg_writer.*          # path → SVG
├── tests/
│   └── sanity.cpp        # scaffolded checks (not yet wired into the build)
├── ui/
│   └── server.py         # optional local browser UI
└── data/, build/         # gitignored — map extracts & build output
```

## Status

Core pipeline (parse → graph → Dijkstra → SVG) is working end-to-end, per the
sample run above. `tests/sanity.cpp` is scaffolded with the intended
correctness checks (haversine accuracy, edge/vertex ratio, path validity,
unreachable-node handling, etc.) but not yet implemented or wired into
`CMakeLists.txt`.

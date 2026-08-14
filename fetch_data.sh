#!/bin/bash
# Usage: ./fetch_data.sh <minLat> <minLon> <maxLat> <maxLon> <output.osm>
BBOX="$1,$2,$3,$4"
curl -s -X POST 'https://overpass-api.de/api/interpreter' \
  --data-urlencode "data=
[out:xml][timeout:300];
(
  way[\"highway\"~\"^(motorway|trunk|primary|secondary|tertiary|unclassified|residential|living_street|motorway_link|trunk_link|primary_link|secondary_link|tertiary_link)\$\"](${BBOX});
);
(._;>;);
out body;
" -o "$5"
echo "Wrote $5 ($(du -h "$5" | cut -f1))"

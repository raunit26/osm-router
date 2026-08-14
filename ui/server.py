#!/usr/bin/env python3
"""
Local UI server for the OSM Route Planner.

Wraps the compiled ./build/router binary: serves a browser page with a
routing form, shells out to the real C++ binary per request, and returns
the SVG + phase timings it printed. No third-party dependencies — just the
Python standard library, mirroring the router's own zero-dependency goal.

Run:
    python3 ui/server.py
Then open:
    http://127.0.0.1:8765
"""

import http.server
import json
import os
import re
import subprocess
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROUTER_BIN = os.path.join(ROOT, "build", "router")
DATA_FILE = os.path.join(ROOT, "data", "noida.osm")
PORT = 8765

# Real named locations, pulled live from OSM (Overpass query for
# railway=station / station=subway within our bbox) rather than guessed —
# mostly Blue Line + Aqua Line metro stations, spread across the whole
# downloaded area so routes between them are actually interesting.
LOCATIONS = [
    {"id": "sector15",   "label": "Noida Sector 15",                "lat": 28.5849, "lon": 77.3116},
    {"id": "sector16",   "label": "Noida Sector 16",                "lat": 28.5781, "lon": 77.3178},
    {"id": "sector18",   "label": "Sector 18 / DLF Mall of India",  "lat": 28.5708, "lon": 77.3261},
    {"id": "botanical",  "label": "Botanical Garden Metro",         "lat": 28.5639, "lon": 77.3344},
    {"id": "golfcourse", "label": "Noida Golf Course",              "lat": 28.5674, "lon": 77.3463},
    {"id": "citycentre", "label": "Noida City Centre (Sec 32)",     "lat": 28.5747, "lon": 77.3562},
    {"id": "sector34",   "label": "Noida Sector 34",                "lat": 28.5803, "lon": 77.3635},
    {"id": "sector52",   "label": "Noida Sector 52",                "lat": 28.5869, "lon": 77.3730},
    {"id": "sector51",   "label": "Noida Sector 51",                "lat": 28.5857, "lon": 77.3753},
    {"id": "sector61",   "label": "Noida Sector 61",                "lat": 28.5976, "lon": 77.3723},
    {"id": "sector59",   "label": "Noida Sector 59",                "lat": 28.6065, "lon": 77.3727},
    {"id": "sector62",   "label": "Sector 62 / Fortis",             "lat": 28.6170, "lon": 77.3736},
    {"id": "electronic", "label": "Noida Electronic City",          "lat": 28.6283, "lon": 77.3750},
    {"id": "amity",      "label": "Amity University (Sec 125)",     "lat": 28.5450, "lon": 77.3330},
    {"id": "sector76",   "label": "Noida Sector 76",                "lat": 28.5653, "lon": 77.3797},
    {"id": "sector101",  "label": "Noida Sector 101",               "lat": 28.5560, "lon": 77.3849},
    {"id": "sector81",   "label": "Noida Sector 81",                "lat": 28.5493, "lon": 77.3899},
    {"id": "nsez",       "label": "NSEZ",                           "lat": 28.5324, "lon": 77.3948},
    {"id": "sector83",   "label": "Noida Sector 83",                "lat": 28.5223, "lon": 77.3964},
    {"id": "sector137",  "label": "Sector 137 Metro",               "lat": 28.5108, "lon": 77.4036},
]

INDEX_HTML = r"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8"/>
<title>OSM Route Planner</title>
<style>
  :root {
    --bg: #0f1420; --panel: #161c2c; --panel2: #1c2438; --border: #2a3350;
    --text: #e8ecf5; --muted: #8b93ab; --accent: #e63946; --accent2: #4a7fe8;
    --green: #2a9d54; --mono: "SF Mono", Menlo, Consolas, monospace;
  }
  * { box-sizing: border-box; }
  body {
    margin: 0; background: var(--bg); color: var(--text);
    font-family: -apple-system, "Segoe UI", Helvetica, Arial, sans-serif;
    display: flex; min-height: 100vh;
  }
  #sidebar {
    width: 340px; flex-shrink: 0; background: var(--panel);
    border-right: 1px solid var(--border); padding: 24px; overflow-y: auto;
  }
  #main { flex: 1; display: flex; flex-direction: column; min-width: 0; }
  h1 { font-size: 18px; margin: 0 0 4px; }
  .subtitle { color: var(--muted); font-size: 12.5px; margin-bottom: 24px; }
  label { display: block; font-size: 12px; color: var(--muted); margin: 16px 0 6px; text-transform: uppercase; letter-spacing: .04em; }
  select, input {
    width: 100%; background: var(--panel2); border: 1px solid var(--border);
    color: var(--text); padding: 9px 10px; border-radius: 6px; font-size: 14px;
  }
  select:focus, input:focus { outline: none; border-color: var(--accent2); }
  .coord-row { display: flex; gap: 8px; margin-top: 6px; }
  .coord-row input { font-family: var(--mono); font-size: 12.5px; }
  button#go {
    width: 100%; margin-top: 22px; padding: 12px; border: none; border-radius: 6px;
    background: var(--accent); color: white; font-size: 14.5px; font-weight: 600;
    cursor: pointer; transition: opacity .15s;
  }
  button#go:hover { opacity: .9; }
  button#go:disabled { opacity: .5; cursor: default; }
  #stats { margin-top: 24px; }
  .stat-row { display: flex; justify-content: space-between; padding: 7px 0; border-bottom: 1px solid var(--border); font-size: 13px; }
  .stat-row .k { color: var(--muted); }
  .stat-row .v { font-family: var(--mono); }
  .stat-row.headline .v { color: var(--accent); font-weight: 700; font-size: 16px; }
  #error { margin-top: 16px; padding: 10px 12px; background: #3a1620; border: 1px solid #6b2530; border-radius: 6px; font-size: 12.5px; color: #ff9aa8; display: none; white-space: pre-wrap; }
  #canvas { flex: 1; display: flex; align-items: center; justify-content: center; overflow: auto; padding: 20px; background:
    radial-gradient(circle at 50% 0%, #141a29, var(--bg)); }
  #canvas svg { max-width: 100%; background: white; border-radius: 8px; box-shadow: 0 8px 40px rgba(0,0,0,.5); }
  #canvas { align-items: flex-start; }
  #placeholder { color: var(--muted); font-size: 14px; text-align: center; }
  #placeholder .big { font-size: 40px; margin-bottom: 12px; }
  #topbar { padding: 14px 24px; border-bottom: 1px solid var(--border); font-size: 12.5px; color: var(--muted); font-family: var(--mono); }
  .spinner { display: none; }
  .spinner.on { display: inline-block; width: 13px; height: 13px; border: 2px solid rgba(255,255,255,.3); border-top-color: white; border-radius: 50%; animation: spin .7s linear infinite; margin-right: 8px; vertical-align: -2px; }
  @keyframes spin { to { transform: rotate(360deg); } }
</style>
</head>
<body>

<div id="sidebar">
  <h1>OSM Route Planner</h1>
  <div class="subtitle">Noida road network · Dijkstra · live C++ binary</div>

  <label>From</label>
  <select id="fromSelect"></select>
  <div class="coord-row">
    <input id="fromLat" type="text" placeholder="lat"/>
    <input id="fromLon" type="text" placeholder="lon"/>
  </div>

  <label>To</label>
  <select id="toSelect"></select>
  <div class="coord-row">
    <input id="toLat" type="text" placeholder="lat"/>
    <input id="toLon" type="text" placeholder="lon"/>
  </div>

  <button id="go"><span class="spinner" id="spinner"></span><span id="goLabel">Find Route</span></button>

  <div id="error"></div>

  <div id="stats"></div>
</div>

<div id="main">
  <div id="topbar">$ ./router --data data/noida.osm --from ... --to ...</div>
  <div id="canvas">
    <div id="placeholder"><div class="big">🗺️</div>Pick two locations and click "Find Route"</div>
  </div>
</div>

<script>
const LOCATIONS = __LOCATIONS_JSON__;
const CUSTOM_IDX = LOCATIONS.length;   // one past the real entries — the "Custom" placeholder

function fillSelect(sel, defaultIdx) {
  LOCATIONS.forEach((loc, i) => {
    const opt = document.createElement("option");
    opt.value = i;
    opt.textContent = loc.label;
    if (i === defaultIdx) opt.selected = true;
    sel.appendChild(opt);
  });
  const custom = document.createElement("option");
  custom.value = CUSTOM_IDX;
  custom.textContent = "Custom (typed manually)";
  sel.appendChild(custom);
}

const fromSelect = document.getElementById("fromSelect");
const toSelect = document.getElementById("toSelect");
const sector18Idx = LOCATIONS.findIndex(l => l.id === "sector18");
const sector62Idx = LOCATIONS.findIndex(l => l.id === "sector62");
fillSelect(fromSelect, sector18Idx);
fillSelect(toSelect, sector62Idx);

function syncCoords(sel, latEl, lonEl) {
  if (Number(sel.value) === CUSTOM_IDX) return;   // nothing to sync — user is typing freely
  const loc = LOCATIONS[sel.value];
  latEl.value = loc.lat;
  lonEl.value = loc.lon;
}
const fromLat = document.getElementById("fromLat"), fromLon = document.getElementById("fromLon");
const toLat = document.getElementById("toLat"), toLon = document.getElementById("toLon");
fromSelect.onchange = () => syncCoords(fromSelect, fromLat, fromLon);
toSelect.onchange = () => syncCoords(toSelect, toLat, toLon);
syncCoords(fromSelect, fromLat, fromLon);
syncCoords(toSelect, toLat, toLon);

// If the user edits the coordinate fields by hand, the dropdown label
// would otherwise keep showing a preset that's no longer accurate — flip
// it to "Custom" so it never lies about what's actually selected.
function markCustom(sel) { sel.value = CUSTOM_IDX; }
fromLat.oninput = () => markCustom(fromSelect);
fromLon.oninput = () => markCustom(fromSelect);
toLat.oninput = () => markCustom(toSelect);
toLon.oninput = () => markCustom(toSelect);

const goBtn = document.getElementById("go");
const goLabel = document.getElementById("goLabel");
const spinner = document.getElementById("spinner");
const errorBox = document.getElementById("error");
const statsBox = document.getElementById("stats");
const canvas = document.getElementById("canvas");
const topbar = document.getElementById("topbar");

function statRow(k, v, headline) {
  return `<div class="stat-row ${headline ? 'headline' : ''}"><span class="k">${k}</span><span class="v">${v}</span></div>`;
}

goBtn.onclick = async () => {
  errorBox.style.display = "none";
  goBtn.disabled = true;
  spinner.classList.add("on");
  goLabel.textContent = "Routing…";

  const body = {
    from_lat: fromLat.value, from_lon: fromLon.value,
    to_lat: toLat.value, to_lon: toLon.value
  };
  topbar.textContent = `$ ./router --data data/noida.osm --from ${body.from_lat},${body.from_lon} --to ${body.to_lat},${body.to_lon}`;

  try {
    const res = await fetch("/route", { method: "POST", body: JSON.stringify(body) });
    const data = await res.json();

    if (data.error) {
      errorBox.textContent = data.error;
      errorBox.style.display = "block";
      statsBox.innerHTML = "";
    } else {
      canvas.innerHTML = data.svg;
      const s = data.stats;
      statsBox.innerHTML =
        statRow("Distance", (s.cost_m ? (parseFloat(s.cost_m)/1000).toFixed(2) + " km" : "—"), true) +
        statRow("Settled nodes", s.settled || "—") +
        statRow("Dijkstra time", (s.dijkstra_s || "—") + " s") +
        statRow("Graph", (s.vertices || "?") + " v / " + (s.edges || "?") + " e") +
        statRow("Parse time", (s.parse_s || "—") + " s") +
        statRow("Build time", (s.build_s || "—") + " s");
    }
  } catch (e) {
    errorBox.textContent = "Request failed: " + e;
    errorBox.style.display = "block";
  } finally {
    goBtn.disabled = false;
    spinner.classList.remove("on");
    goLabel.textContent = "Find Route";
  }
};
</script>
</body>
</html>
"""


class Handler(http.server.BaseHTTPRequestHandler):
    def _send(self, code, content_type, body):
        self.send_response(code)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path in ("/", "/index.html"):
            html = INDEX_HTML.replace("__LOCATIONS_JSON__", json.dumps(LOCATIONS))
            self._send(200, "text/html; charset=utf-8", html.encode())
        else:
            self._send(404, "text/plain", b"not found")

    def do_POST(self):
        if self.path != "/route":
            self._send(404, "text/plain", b"not found")
            return

        length = int(self.headers.get("Content-Length", 0))
        raw = self.rfile.read(length)
        try:
            req = json.loads(raw)
            from_lat, from_lon = float(req["from_lat"]), float(req["from_lon"])
            to_lat, to_lon = float(req["to_lat"]), float(req["to_lon"])
        except Exception as e:
            self._send(400, "application/json", json.dumps({"error": f"bad request: {e}"}).encode())
            return

        fd, svg_path = tempfile.mkstemp(suffix=".svg")
        os.close(fd)

        cmd = [
            ROUTER_BIN, "--data", DATA_FILE,
            "--from", f"{from_lat},{from_lon}",
            "--to", f"{to_lat},{to_lon}",
            "--out", svg_path,
        ]
        try:
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=30)
        except subprocess.TimeoutExpired:
            self._send(504, "application/json", json.dumps({"error": "router timed out"}).encode())
            return
        except FileNotFoundError:
            self._send(500, "application/json", json.dumps(
                {"error": f"router binary not found at {ROUTER_BIN} — build it first"}).encode())
            return

        if proc.returncode != 0 or not os.path.exists(svg_path):
            self._send(200, "application/json", json.dumps({
                "error": (proc.stderr or "router failed").strip()
            }).encode())
            return

        with open(svg_path, "r") as f:
            svg_content = f.read()
        os.unlink(svg_path)

        stdout = proc.stdout
        stats = {}
        m = re.search(r"parse:\s+([\d.]+) s\s+\((\d+) nodes, (\d+) ways\)", stdout)
        if m:
            stats["parse_s"], stats["nodes"], stats["ways"] = m.groups()
        m = re.search(r"build graph:\s+([\d.]+) s\s+\((\d+) vertices, (\d+) edges\)", stdout)
        if m:
            stats["build_s"], stats["vertices"], stats["edges"] = m.groups()
        m = re.search(r"dijkstra:\s+([\d.]+) s\s+\((\d+) settled, ([\d.]+) m\)", stdout)
        if m:
            stats["dijkstra_s"], stats["settled"], stats["cost_m"] = m.groups()

        self._send(200, "application/json", json.dumps({
            "svg": svg_content, "stats": stats, "log": stdout
        }).encode())

    def log_message(self, format, *args):
        pass  # keep the terminal quiet; errors still surface via responses


def main():
    if not os.path.exists(ROUTER_BIN):
        print(f"error: router binary not found at {ROUTER_BIN}")
        print("Build it first:")
        print("  cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j")
        return
    if not os.path.exists(DATA_FILE):
        print(f"error: data file not found at {DATA_FILE}")
        return

    server = http.server.HTTPServer(("127.0.0.1", PORT), Handler)
    print(f"OSM Router UI running at http://127.0.0.1:{PORT}")
    print("Press Ctrl+C to stop.")
    server.serve_forever()


if __name__ == "__main__":
    main()

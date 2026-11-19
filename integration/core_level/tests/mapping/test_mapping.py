"""Light test for the core-level optimizer's explicit identity baseline.

Runs --identity on a fixed reference system.json into a temp dir and checks:
  - mapping.json: identity positions == unit_mapping block layout, bijection,
    explicit identity kind, echoed params
  - mapping.svg: one square per unit (2016 rects), 144 SE-highlighted units
    (4 copy nodes x 36 cores), deterministic across two runs
  - mapper integration: topology_mapper --mapping consumes the baseline's
    mapping.json; the graph is graph_check-verified and IDENTICAL to the
    no-flag output except the header's placement note (identity mapping);
    a corrupted mapping is rejected loudly
From the repository root: python integration/core_level/tests/mapping/test_mapping.py
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.abspath(os.path.join(HERE, "..", ".."))          # integration/core_level
REPO = os.path.abspath(os.path.join(CORE, "..", ".."))
sys.path.insert(0, CORE)
from unit_mapping import unit_to_grid                             # noqa: E402

OPT = os.path.join(CORE, "mapping_optimizer.py")
sys.path.insert(0, os.path.join(CORE, "tests"))
from reference_system import write_reference_system

TMP = tempfile.mkdtemp(prefix="map_opt_core_")
SYSTEM = os.path.join(TMP, "system.json")
write_reference_system(SYSTEM)
fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


r = subprocess.run([sys.executable, OPT, "--system_config", SYSTEM,
                    "--identity",
                    "--out", os.path.join(TMP, "mapping.json")],
                   capture_output=True, text=True)
check(r.returncode == 0, f"identity export runs clean{'' if r.returncode == 0 else ': ' + r.stderr.strip()[-200:]}")
if r.returncode != 0:
    print("FAILURES: 1")
    sys.exit(1)

doc = json.load(open(os.path.join(TMP, "mapping.json")))
check(doc["placeholder"] is False and doc["kind"] == "identity", "explicit identity baseline")
check(doc["grid"] == {"rows": 42, "cols": 48}, "grid pinned to 42x48 (fixed reference fixture)")
check(doc["num_units"] == 2016 and doc["cores_per_node"] == 36, "2016 units / 36 cores per node")

pos = doc["positions"]
check(sorted(map(int, pos)) == list(range(2016)), "positions cover unit ids 0..2015")
ok = all(tuple(pos[str(u)]) == unit_to_grid(u, 8, 6, 6) for u in range(2016))
check(ok, "every position == unit_mapping block layout (identity)")
cells = sorted(tuple(p) for p in pos.values())
check(cells == sorted((x, y) for y in range(42) for x in range(48)),
      "positions are a bijection onto all 2016 cells")
check(doc["params"]["seed"] == 42 and doc["params"]["sa_iters"] == 120000,
      "search defaults echoed in params")

svg = open(os.path.join(TMP, "mapping.svg"), encoding="utf-8").read()
n_rects = svg.count("<rect ") - 1 - svg.count('class="node-block"')
check(n_rects == 2016, f"SVG has one square per unit (found {n_rects})")
n_se = svg.count('stroke="#c00000"')
check(n_se == 144, f"SVG highlights the 4 SE copy nodes x 36 units (found {n_se})")
check(all(f">{u}</text>" in svg for u in (0, 1, 35, 36, 2015)),
      "SVG labels carry the unit ids")

# determinism: a second run is byte-identical
r2 = subprocess.run([sys.executable, OPT, "--system_config", SYSTEM,
                      "--identity",
                      "--out", os.path.join(TMP, "mapping2.json")],
                     capture_output=True, text=True)
same = (r2.returncode == 0
        and open(os.path.join(TMP, "mapping.json"), "rb").read()
        == open(os.path.join(TMP, "mapping2.json"), "rb").read()
        and open(os.path.join(TMP, "mapping.svg"), "rb").read()
        == open(os.path.join(TMP, "mapping2.svg"), "rb").read())
check(same, "two runs byte-identical (deterministic)")

# --- mapper integration: --mapping consumes the explicit baseline mapping.json ---
sys.path.insert(0, os.path.join(CORE, "tests", "mapper"))
from graph_check import check_graph, derive_convention            # noqa: E402

MAPPER = os.path.join(CORE, "topology_mapper.py")
MESH44 = os.path.join(REPO, "noc-simulator", "data", "Mesh4x4")
conv = derive_convention(MESH44)

g_default = os.path.join(TMP, "Cores_default")
g_mapped = os.path.join(TMP, "Cores_mapped")
r3 = subprocess.run([sys.executable, MAPPER, "--system_config", SYSTEM,
                     "--out", g_default], capture_output=True, text=True)
r4 = subprocess.run([sys.executable, MAPPER, "--system_config", SYSTEM,
                     "--out", g_mapped, "--mapping",
                     os.path.join(TMP, "mapping.json")], capture_output=True, text=True)
check(r3.returncode == 0 and r4.returncode == 0,
      "mapper runs clean with and without --mapping"
      + ("" if r3.returncode == 0 and r4.returncode == 0
         else f" ({(r3.stderr or r4.stderr).strip()[-200:]})"))
if r3.returncode == 0 and r4.returncode == 0:
    try:
        n, links = check_graph(g_mapped, 56, 7, 8, 6, 6, "MeshCore", conv)
        check(n == 2016 and links == 3942,
              "mapped graph graph_check-verified (2016 units, 3942 links)")
    except AssertionError as e:
        check(False, f"mapped graph verification: {e}")
    a = open(g_default, encoding="utf-8").read().splitlines()
    b = open(g_mapped, encoding="utf-8").read().splitlines()
    check(len(a) == len(b) and a[2] != b[2] and a[:2] == b[:2] and a[3:] == b[3:],
          "identity mapping: graph identical to default except the header "
          "placement note")

    # corrupted mapping (duplicate cell) is rejected loudly
    bad = json.load(open(os.path.join(TMP, "mapping.json")))
    bad["positions"]["5"] = bad["positions"]["0"]  # duplicate cell -> not a bijection
    bad_path = os.path.join(TMP, "mapping_bad.json")
    json.dump(bad, open(bad_path, "w"))
    r5 = subprocess.run([sys.executable, MAPPER, "--system_config", SYSTEM,
                         "--out", os.path.join(TMP, "Cores_bad"),
                         "--mapping", bad_path], capture_output=True, text=True)
    check(r5.returncode != 0 and "bijection" in r5.stderr,
          f"corrupted mapping rejected (rc={r5.returncode})")

shutil.rmtree(TMP, ignore_errors=True)
print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)

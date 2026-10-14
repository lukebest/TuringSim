"""Mapping optimizer + mapper --mapping tests (opt_map.md, plan item M5).

Synthetic, self-contained (no WG fixture needed):
  1. parse_dag: pinned packet counts per (src,dst) and per class on a hand-written DAG
     (ring uids, bpp>0 '#k' suffixes, COMPUTE/BARRIER/DEP ignored)
  2. shape library: sizes, connectivity, compactness bound, D4 dedup, determinism,
     thin-grid fallback
  3. packing + assignment validity: disjoint footprints covering the grid, bijection
  4. end-to-end CLI on a synthetic clustered DAG: determinism (same seed -> identical
     mapping.json) and optimized cost < identity cost
  5. mapper: identity output identical to Wafer56 after newline normalization;
     --mapping output fully verified by graph_check + coordinates match mapping.json
Run from anywhere:  python tests/mapping/test_mapping.py
"""
import json
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
NODE = os.path.join(HERE, "..", "..")              # integration/node_level
INTEG = os.path.join(NODE, "..")                   # integration
REPO = os.path.join(INTEG, "..")                   # workspace root
sys.path.insert(0, NODE)
sys.path.insert(0, os.path.join(NODE, "tests", "mapper"))
import mapping_optimizer as mo  # noqa: E402
from graph_check import derive_convention, check_graph  # noqa: E402

MAPPER = os.path.join(NODE, "topology_mapper.py")
OPT = os.path.join(NODE, "mapping_optimizer.py")
REAL_SYS = os.path.join(REPO, "wse-workload-generator", "configs", "system.json")
REPO_WAFER56 = os.path.join(REPO, "noc-simulator", "data", "Wafer56")
MESH44 = os.path.join(REPO, "noc-simulator", "data", "Mesh4x4")

TMP = tempfile.mkdtemp(prefix="mapping_test_")
fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


# ---------------------------------------------------------------- 1. parse_dag

print("1. parse_dag: pinned counts and classes")
dag1 = os.path.join(TMP, "pinned.dag")
with open(dag1, "w", encoding="utf-8") as fh:
    fh.write("# hand-written dag\n"
             "OP l0_ar_sp@n0_d4 COMM 0 4\n"
             "OP l0_ar_sp@n4_d0 COMM 4 0\n"
             "OP l0_ar_tp@n0_d1 COMM 0 1\n"
             "OP l0_ar_tp@n1_d2 COMM 1 2\n"
             "OP l0_ar_tp@n2_d3 COMM 2 3\n"
             "OP l0_ar_tp@n3_d0 COMM 3 0\n"
             "OP l0_dense_ar@n0_d1 COMM 0 1\n"
             "OP lm_head_ar@n0_d1 COMM 0 1\n"
             "OP l0_moe_a2a_disp@n0_d9 COMM 0 9\n"
             "OP l0_moe_a2a_disp@n0_d9#0 COMM 0 9\n"
             "OP l0_moe_a2a_disp@n0_d9#1 COMM 0 9\n"
             "OP l0_moe_multicast_dp@n0_d1 COMM 0 1\n"
             "OP l0_moe_multicast_dp@n0_d2 COMM 0 2\n"
             "OP l0_moe_unicast_5@n3_d7 COMM 3 7\n"
             "OP l0_moe_ag_disp@n2_d5 COMM 2 5\n"
             "OP comp@n0 COMPUTE 5\n"
             "OP gate BARRIER\n"
             "DEP comp@n0 l0_ar_sp@n0_d4\n")
W, Wcls = mo.parse_dag(dag1)
check(W[(0, 4)] == 1 and W[(4, 0)] == 1, "ring transfers counted per direction")
check(W[(0, 9)] == 3, "bpp>0 '#k' suffixes: 3 packets on (0,9)")
check(sum(Wcls["sp"].values()) == 2, "class sp: 2 packets")
check(sum(Wcls["tp"].values()) == 4, "class tp: 4 packets")
check(sum(Wcls["dense"].values()) == 2, "class dense: _dense_ar + lm_head_ar")
check(sum(Wcls["a2a"].values()) == 3, "class a2a: 3 packets")
check(sum(Wcls["mcdp"].values()) == 2, "class mcdp: 2 packets")
check(sum(Wcls["moe_uc"].values()) == 1, "class moe_uc: 1 packet")
check(sum(Wcls["ag"].values()) == 1, "class ag: 1 packet")
check(sum(W.values()) == 15, "COMPUTE/BARRIER/DEP lines contribute no traffic")

# ------------------------------------------------------------- 2. shape library

print("2. shape library")
lib = mo.build_shape_library(8, 7, 8)
check(all(len(s) == 8 for s in lib), "all shapes have C=8 cells")
check(all(mo._connected(s) for s in lib), "all shapes connected")
best_rect = min(mo._rect_avg(a, 8 // a) for a in range(1, 9) if 8 % a == 0)
check(all(mo._avg_pairwise(s) <= 1.20 * best_rect + 1e-9 for s in lib),
      f"compactness bound held (best rect avg {best_rect:.3f})")
check(frozenset((x, y) for x in range(2) for y in range(4)) in lib
      or frozenset((x, y) for x in range(4) for y in range(2)) in lib,
      "2x4 block is in the library")
check(len(set(lib)) == len(lib), "D4 canonicalization: no duplicate shapes")
check(lib == mo.build_shape_library(8, 7, 8), "library generation is deterministic")
thin = mo.build_shape_library(8, 1, 8)
check(len(thin) >= 1 and all(max(y for _, y in s) < 1 for s in thin),
      "thin 1x8 grid: fallback shape fits the grid")

# --------------------------------------------------- 3. packing/assignment validity

print("3. packing + assignment validity (16 nodes, 4x4, C=8)")
n, rows, cols, C = 16, 4, 4, 8
clusters = [list(range(0, 8)), list(range(8, 16))]
Wt = {}
for i in range(4):                       # sp pairs (i, i+4) per cluster
    Wt[(i, i + 4)] = 50
    Wt[(i + 4, i)] = 50
    Wt[(8 + i, 12 + i)] = 50
    Wt[(12 + i, 8 + i)] = 50
for s in range(8):                       # mcdp full mesh in cluster 0
    for d in range(8):
        if s != d:
            Wt[(s, d)] = Wt.get((s, d), 0) + 5
for s in range(1, 8):                    # shared window -> node 0
    Wt[(s, 0)] = 30
model = mo.CostModel(Wt, n)
shapes = mo.build_shape_library(C, rows, cols)
packs = mo.pack_clusters(clusters, shapes, rows, cols, model, beam=8)
all_cells = [(x, y) for y in range(rows) for x in range(cols)]
ok_pack = ok_assign = True
for pack in packs:
    cells = [c for fp in pack for c in fp]
    ok_pack &= sorted(cells) == sorted(all_cells) and len(cells) == n
    cell_of = mo.assign_nodes(pack, clusters, model)
    ok_assign &= sorted(cell_of) == sorted(all_cells)
check(ok_pack, "every packing: disjoint C-cell footprints covering the whole grid")
check(ok_assign, "every assignment: bijection node -> cell")
pack = packs[0]
cell_of = mo.assign_nodes(pack, clusters, model)
model.set_positions(cell_of)
cost_opt = model.total()
model.set_positions([(i % cols, i // cols) for i in range(n)])
cost_id = model.total()
check(cost_opt <= cost_id, f"construction cost {cost_opt:.0f} <= identity {cost_id:.0f}")

print("3b. cluster-order optimization (dp=3, known optimum)")
clusters3 = [list(range(0, 8)), list(range(8, 16)), list(range(16, 24))]
W3 = {}
for u in clusters3[0]:          # heavy traffic ONLY between clusters 0 and 2
    for v in clusters3[2]:
        W3[(u, v)] = 10
model3 = mo.CostModel(W3, 24)
F_left = frozenset((x, y) for x in range(2) for y in range(4))
F_mid = frozenset((x + 2, y) for x in range(2) for y in range(4))
F_right = frozenset((x + 4, y) for x in range(2) for y in range(4))
pack3 = mo.optimize_cluster_order((F_left, F_mid, F_right), clusters3, model3)
check(pack3[1] == F_right,
      "light cluster 1 takes the far footprint; heavy pair (0,2) becomes adjacent")
check({pack3[0], pack3[2]} == {F_left, F_mid}, "clusters 0 and 2 occupy adjacent footprints")

# ------------------------------------------------------------- 4. end-to-end CLI

print("4. end-to-end CLI: synthetic clustered DAG (determinism + beats identity)")


def write_synthetic(path, layers=3):
    lines = []

    def comm(uid, s, d, k=1):
        for i in range(k):
            suf = "" if k == 1 else f"#{i}"
            lines.append(f"OP {uid}@n{s}_d{d}{suf} COMM {s} {d}")

    for layer in range(layers):
        b = f"decode{layer}"
        for c in (0, 8):                              # sp pairs, both directions
            for i in range(4):
                comm(f"{b}_attn_absorb_ar_sp", c + i, c + i + 4)
                comm(f"{b}_attn_absorb_ar_sp", c + i + 4, c + i)
        for g in range(4):                            # tp rings over 4-blocks
            grp = [g * 4 + j for j in range(4)]
            for idx in range(4):
                comm(f"{b}_attn_absorb_ar_tp", grp[idx], grp[(idx + 1) % 4])
        for d in range(1, 8):                        # mcdp from node 0
            comm(f"{b}_moe_multicast_dp", 0, d)
        for s in range(1, 8):                         # shared windows -> 0 and 8
            comm(f"{b}_moe_a2a_disp", s, 0)
        for s in range(9, 16):
            comm(f"{b}_moe_a2a_disp", s, 8)
        comm(f"{b}_moe_combine_a2a", 2, 11, k=2)      # light a2a noise, bpp>0
        comm(f"{b}_moe_combine_a2a", 13, 4)
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("# synthetic mapping test dag\n" + "\n".join(lines) + "\n")


sys_cfg = os.path.join(TMP, "sys16.json")
with open(sys_cfg, "w", encoding="utf-8") as fh:
    json.dump({"decode": {"num_nodes": 16, "node_grid": [4, 4], "dp_attn": 2,
                          "tp_attn": 4, "sp": 2, "n_redundant_shared_exp": 2}}, fh)
dag2 = os.path.join(TMP, "synthetic.dag")
write_synthetic(dag2)

outs = []
for run in (1, 2):
    out = os.path.join(TMP, f"mapping{run}.json")
    r = subprocess.run([sys.executable, OPT, "--dag", dag2, "--system_config", sys_cfg,
                        "--out", out, "--beam", "8", "--top_k", "2",
                        "--sa_iters", "2000", "--seed", "42"],
                       capture_output=True, text=True)
    check(r.returncode == 0, f"optimizer run {run} exits clean"
          + ("" if r.returncode == 0 else f" ({r.stderr.strip()[-300:]})"))
    outs.append(out)
with open(outs[0], encoding="utf-8") as fh:
    m1 = fh.read()
with open(outs[1], encoding="utf-8") as fh:
    m2 = fh.read()
check(m1 == m2, "same seed -> byte-identical mapping.json (determinism)")
m = json.loads(m1)
check(m["cost_optimized"] < m["cost_identity"],
      f"optimized cost {m['cost_optimized']:.0f} < identity {m['cost_identity']:.0f}")
pos = {int(k): tuple(v) for k, v in m["positions"].items()}
check(sorted(pos) == list(range(16))
      and sorted(pos.values()) == sorted((x, y) for y in range(4) for x in range(4)),
      "mapping.json positions form a bijection onto the 4x4 grid")

svg = os.path.join(TMP, "mapping1.svg")  # written next to every mapping.json run
check(os.path.isfile(svg), "placement diagram SVG written next to mapping.json")
t = open(svg, encoding="utf-8").read()
check(t.count("<rect") == 16 + 1, "SVG: one rect per cell (+ background)")
check(all(f">{n}<" in t or f">{n} " in t for n in range(16)),
      "SVG: every node id labeled inside its cell")
check(t.count(">c0<") == 8 and t.count(">c1<") == 8,
      "SVG: cluster tags shown for both dp_attn clusters")
check("SE" in t and '#c00000' in t, "SVG: shared-expert copies marked with red border")

# --------------------------------------------------------------------- 5. mapper

print("5. mapper: identity backward-compat + --mapping graph validity")
ident_out = os.path.join(TMP, "Wafer56_ident")
r = subprocess.run([sys.executable, MAPPER, "--system_config", REAL_SYS,
                    "--out", ident_out], capture_output=True, text=True)
check(r.returncode == 0, "identity mapper run (real system.json) exits clean")
with open(ident_out, "rb") as fh:
    ident_bytes = fh.read()
with open(REPO_WAFER56, "rb") as fh:
    repo_bytes = fh.read()
check(ident_bytes.replace(b"\r\n", b"\n") == repo_bytes.replace(b"\r\n", b"\n"),
      "identity output matches checked-in Wafer56 (LF/CRLF normalized)")

mapped_out = os.path.join(TMP, "Wafer16_mapped")
r = subprocess.run([sys.executable, MAPPER, "--system_config", sys_cfg,
                    "--mapping", outs[0], "--out", mapped_out],
                   capture_output=True, text=True)
check(r.returncode == 0, "mapper --mapping run exits clean"
      + ("" if r.returncode == 0 else f" ({r.stderr.strip()[-300:]})"))
conv = derive_convention(MESH44)


def check_mapped_graph(path, num_nodes, rows, cols, node_type, conv, positions):
    """Independent check of a mapped graph: coordinates follow `positions` (any
    bijection onto the grid), edges follow the derived port convention with reverses,
    and the link set is exactly the full grid adjacency."""
    import graph_check
    head, nodes, edges = graph_check._parse(path)
    n, max_x, max_y = head
    assert n == num_nodes, f"HeadLine nodes {n} != {num_nodes}"
    assert (max_x, max_y) == (cols - 1, rows - 1), "bad HeadLine max"
    assert set(nodes) == set(range(num_nodes)), "node ids != 0..N-1"
    at = {}
    for nid, (x, y, t) in nodes.items():
        assert t == node_type, f"node {nid}: type {t} != {node_type}"
        assert 0 <= x <= max_x and 0 <= y <= max_y, f"node {nid} out of bounds"
        assert (x, y) == tuple(positions[nid]), \
            f"node {nid} at ({x},{y}) != mapping {tuple(positions[nid])}"
        at[(x, y)] = nid
    assert len(at) == num_nodes, "coordinates are not a bijection onto the grid"
    rev = {d: rd for d, (dx, dy) in conv.items()
           for rd, (rx, ry) in conv.items() if (rx, ry) == (-dx, -dy)}
    edge_set = set(edges)
    assert len(edge_set) == len(edges), "duplicate EdgeLines"
    adj = set()
    for a, d, b in edge_set:
        ax, ay, _ = nodes[a]
        bx, by, _ = nodes[b]
        assert (bx - ax, by - ay) == conv[d], f"edge {a} {d} {b}: delta != convention"
        assert (b, rev[d], a) in edge_set, f"edge {a} {d} {b}: reverse missing"
        adj.add((min(a, b), max(a, b)))
    expected_adj = set()
    for y in range(rows):
        for x in range(cols):
            if x + 1 < cols:
                expected_adj.add((min(at[(x, y)], at[(x + 1, y)]),
                                  max(at[(x, y)], at[(x + 1, y)])))
            if y + 1 < rows:
                expected_adj.add((min(at[(x, y)], at[(x, y + 1)]),
                                  max(at[(x, y)], at[(x, y + 1)])))
    assert adj == expected_adj, (f"link set mismatch: missing {sorted(expected_adj - adj)[:3]}, "
                                 f"extra {sorted(adj - expected_adj)[:3]}")
    return n, len(adj)


try:
    nn, links = check_mapped_graph(mapped_out, 16, 4, 4, "MeshCore", conv, pos)
    check(links == 3 * 4 + 4 * 3, f"mapped graph fully verified ({nn} nodes, {links} links)")
except AssertionError as e:
    check(False, f"mapped graph verification: {e}")
nodelines = {}
with open(mapped_out, encoding="utf-8") as fh:
    for line in fh:
        p = line.split()
        if p and p[0] == "NodeLine":
            nodelines[int(p[1])] = (int(p[2]), int(p[3]))
check(nodelines == pos, "mapped NodeLine coordinates == mapping.json positions")

# bad mappings must fail loudly
bad = os.path.join(TMP, "bad_mapping.json")
bm = json.loads(m1)
bm["positions"]["0"] = bm["positions"]["1"]  # duplicate cell -> not a bijection
with open(bad, "w", encoding="utf-8") as fh:
    json.dump(bm, fh)
r = subprocess.run([sys.executable, MAPPER, "--system_config", sys_cfg,
                    "--mapping", bad, "--out", os.path.join(TMP, "bad_out")],
                   capture_output=True, text=True)
check(r.returncode != 0 and "bijection" in (r.stdout + r.stderr),
      "non-bijective mapping rejected with a clear error")

print()
if fails:
    print(f"FAIL: {len(fails)} check(s) failed")
    sys.exit(1)
print("all mapping checks passed")

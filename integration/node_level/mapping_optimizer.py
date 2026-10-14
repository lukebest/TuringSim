"""Mapping optimizer: WSE node ids -> NoC grid positions (design: opt_map.md).

Standalone tool. Reads the adapter DAG (an exact packet list) into a directed traffic
matrix W[src][dst] = packet count, then searches for the node -> (x, y) placement that
minimizes

    cost(pos) = sum over (src,dst), W>0 of  W[src][dst] * manhattan(pos[src], pos[dst])

which equals the total packet-hops under shortest-path routing (1 hop per cycle).

Search (all deterministic, seeded):
  step 1    cluster footprint packing   - beam over a library of compact connected
                                          C-cell shapes (C = tp_attn * sp)
  step 2+3  per-cluster node assignment - greedy by traffic degree + 2-opt hill climb;
                                          shared-expert windows and SP pairs are placed
                                          well automatically because their traffic rows
                                          dominate; top-K packings kept by true cost
  refine    simulated annealing         - pair swaps with O(degree) incremental deltas,
                                          budget split across the top-K constructions

Output: mapping.json, consumed by topology_mapper.py --mapping. Only NodeLine
coordinates change; NoC node id stays == WSE node id, so the DAG, adapter, protocol,
and simulator engine are untouched.

Run from anywhere:  python mapping_optimizer.py --dag <dag> [--system_config ...]
"""

import argparse
import json
import math
import random
import sys
from collections import defaultdict
from dataclasses import dataclass
from itertools import combinations, permutations
from pathlib import Path

# --------------------------------------------------------------------- traffic


def classify(base_uid):
    """Comm-class tag for the cost report (base uid = the part before '@n')."""
    if base_uid.endswith("_ar_sp"):
        return "sp"
    if base_uid.endswith("_ar_tp"):
        return "tp"
    if "_dense_ar" in base_uid or base_uid.endswith("lm_head_ar"):
        return "dense"
    if base_uid.endswith("_multicast_dp"):
        return "mcdp"
    if "_a2a_disp" in base_uid or "_combine_a2a" in base_uid:
        return "a2a"
    if "_multicast_exp" in base_uid:
        return "moe_mc"
    if "_unicast" in base_uid:
        return "moe_uc"
    if "_ag_" in base_uid:
        return "ag"
    return "other"


def parse_dag(dag_path):
    """DAG file -> (W, Wcls): directed packet counts per (src,dst), total and per class."""
    W = defaultdict(int)
    Wcls = defaultdict(lambda: defaultdict(int))
    with open(dag_path, "r", encoding="utf-8") as fh:
        for line in fh:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split()
            if parts[0] != "OP":
                continue  # DEP lines carry no traffic
            if len(parts) < 5 or parts[2] != "COMM":
                continue  # COMPUTE / BARRIER ops emit no packets
            uid, src, dst = parts[1], int(parts[3]), int(parts[4])
            W[(src, dst)] += 1
            Wcls[classify(uid.split("@", 1)[0])][(src, dst)] += 1
    if not W:
        sys.exit(f"ERROR: {dag_path} contains no COMM ops - nothing to optimize")
    return W, Wcls


# ----------------------------------------------------------------- cost model


class CostModel:
    """cost = sum_{u<v} Sw[u][v] * manhattan(pos[u], pos[v]) with O(deg) swap deltas.

    Sw is the symmetrized traffic Sw[u][w] = W[u][w] + W[w][u]; manhattan distance is
    symmetric, so the symmetrized sum equals the directed total exactly.
    """

    def __init__(self, W, n, *, distance_weights=(1, 1), integer_weights=False):
        self.n = n
        if (len(distance_weights) != 2 or
                any(type(value) is not int or value <= 0 for value in distance_weights)):
            raise ValueError("distance_weights must contain two positive integers")
        self.distance_weights = tuple(distance_weights)
        self.zero = 0 if integer_weights else 0.0
        self.epsilon = 0 if integer_weights else 1e-9
        self.rows = [defaultdict(int if integer_weights else float) for _ in range(n)]
        for (s, d), w in W.items():
            if integer_weights and (type(w) is not int or w < 0):
                raise ValueError("integer_weights requires nonnegative integer packet counts")
            if s == d:
                continue  # self-traffic has distance 0 under any placement
            self.rows[s][d] += w
            self.rows[d][s] += w
        self.pos = None  # list of (x, y) per node id

    def set_positions(self, pos):
        self.pos = list(pos)

    @staticmethod
    def dist(a, b):
        return abs(a[0] - b[0]) + abs(a[1] - b[1])

    def distance(self, a, b):
        """Optional physical cell spacing; defaults retain node-level distances."""
        sx, sy = self.distance_weights
        return sx * abs(a[0] - b[0]) + sy * abs(a[1] - b[1])

    def total(self):
        pos = self.pos
        tot = self.zero
        for u in range(self.n):
            pu = pos[u]
            row = self.rows[u]
            for w, wt in row.items():
                if w > u:
                    pw = pos[w]
                    tot += wt * self.distance(pu, pw)
        return tot

    def swap_delta(self, u, v, placed=None):
        """Cost change of swapping the cells of u and v (not applied).

        placed=None scores the full cost; otherwise nodes outside `placed` are skipped
        (their terms are not part of the partial cost during construction).
        """
        pos = self.pos
        pu, pv = pos[u], pos[v]
        delta = self.zero
        for w, wu in self.rows[u].items():
            if w == u or w == v:
                continue
            if placed is not None and w not in placed:
                continue
            pw = pos[w]
            delta += wu * (self.distance(pv, pw) - self.distance(pu, pw))
        for w, wv in self.rows[v].items():
            if w == u or w == v:
                continue
            if placed is not None and w not in placed:
                continue
            pw = pos[w]
            delta += wv * (self.distance(pu, pw) - self.distance(pv, pw))
        return delta

    def swap(self, u, v):
        self.pos[u], self.pos[v] = self.pos[v], self.pos[u]


# ------------------------------------------------------------ shape library


def _norm(cells):
    mx = min(x for x, _ in cells)
    my = min(y for _, y in cells)
    return tuple(sorted((x - mx, y - my) for x, y in cells))


def _canonical(cells):
    """D4-canonical form (min over 8 symmetries of the normalized cell tuple)."""
    best = None
    for mirror in (False, True):
        for rot in range(4):
            pts = list(cells)
            if mirror:
                pts = [(-x, y) for x, y in pts]
            for _ in range(rot):
                pts = [(-y, x) for x, y in pts]
            c = _norm(pts)
            if best is None or c < best:
                best = c
    return best


def _connected(cells):
    start = next(iter(cells))
    seen = {start}
    stack = [start]
    while stack:
        x, y = stack.pop()
        for nb in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if nb in cells and nb not in seen:
                seen.add(nb)
                stack.append(nb)
    return len(seen) == len(cells)


def _avg_pairwise(cells, distance=CostModel.dist):
    if len(cells) < 2:
        return 0.0
    tot = 0
    for a, b in combinations(sorted(cells), 2):
        tot += distance(a, b)
    return tot / (len(cells) * (len(cells) - 1) / 2)


def _rect_avg(a, b):
    if a * b < 2:
        return 0.0
    # sum of pairwise manhattan distances on an a-wide x b-tall grid / number of pairs.
    # Sum |dx| over all pairs = b^2 * S(a) (b cells per x-column), likewise for |dy|.
    def S(n):
        return sum(d * (n - d) for d in range(1, n))

    return (b * b * S(a) + a * a * S(b)) / (a * b * (a * b - 1) / 2)


def build_shape_library(C, rows, cols, max_dim=4, compact_factor=1.20):
    """Connected C-cell shapes with bounding box <= max_dim, compactness-filtered.

    For C > 16 the combinatorial enumeration is skipped (rectangles only). Shapes that
    do not fit the grid are dropped; if nothing remains, the best-fitting rectangle
    (possibly a line) is used so thin grids still pack. Returns a deterministic list
    of frozensets of (x, y).
    """
    rect_avgs = []
    for a in range(1, C + 1):
        if C % a == 0:
            b = C // a
            if max(a, b) <= 2 * max_dim:  # keep line-of-C reachable as a fallback
                rect_avgs.append(_rect_avg(a, b))
    if not rect_avgs:
        rect_avgs = [_rect_avg(1, C)]
    threshold = compact_factor * min(rect_avgs)

    def fits(cells):
        return max(x for x, _ in cells) < cols and max(y for _, y in cells) < rows

    shapes = set()
    if C <= max_dim * max_dim:
        boxes = [(bw, bh) for bw in range(1, max_dim + 1) for bh in range(1, max_dim + 1)
                 if bw * bh >= C]
        for bw, bh in boxes:
            box = [(x, y) for x in range(bw) for y in range(bh)]
            for combo in combinations(range(len(box)), C):
                cells = frozenset(box[i] for i in combo)
                if _connected(cells):
                    shapes.add(_canonical(cells))
    out = [frozenset(s) for s in shapes
           if _avg_pairwise(s) <= threshold + 1e-9 and fits(frozenset(s))]
    if not out:  # safety: never return an empty library (thin grids -> rectangle/line)
        best = None
        for a in range(1, C + 1):
            if C % a:
                continue
            for w, h in ((a, C // a), (C // a, a)):
                if w <= cols and h <= rows:
                    avg = _rect_avg(w, h)
                    if best is None or avg < best[0]:
                        best = (avg, w, h)
        assert best is not None, f"no {C}-cell rectangle fits a {rows}x{cols} grid"
        out = [frozenset((x, y) for x in range(best[1]) for y in range(best[2]))]
    out.sort(key=lambda s: (_avg_pairwise(s), sorted(s)))
    return out


# ------------------------------------------------------- step 1: pack clusters


def _centroid(cells):
    xs = [x for x, _ in cells]
    ys = [y for _, y in cells]
    return sum(xs) / len(xs), sum(ys) / len(ys)


def _greedy_carve(free, C, distance=CostModel.dist):
    """Greedily pick C cells out of `free` minimizing added pairwise distance.

    Guarantees a feasible footprint for any free region with >= C cells (possibly
    disconnected); compactness emerges from the distance-minimizing growth.
    """
    free = set(free)

    def n_neighbors(c):
        return sum(1 for nb in ((c[0] + 1, c[1]), (c[0] - 1, c[1]),
                                (c[0], c[1] + 1), (c[0], c[1] - 1)) if nb in free)

    seed = max(sorted(free), key=n_neighbors)
    cells = {seed}
    free.remove(seed)
    while len(cells) < C:
        best, best_d = None, None
        for c in sorted(free):
            d = sum(distance(c, xy) for xy in cells)
            if best_d is None or d < best_d:
                best, best_d = c, d
        cells.add(best)
        free.remove(best)
    return frozenset(cells)


def pack_clusters(clusters, shapes, rows, cols, model, beam, *, translated_centroids=False):
    """Beam-pack the clusters onto the grid; returns a list of packings.

    A packing is a tuple of per-cluster footprints (frozensets of cells). Candidates are
    scored on the global proxy: intra-cluster traffic x shape average distance +
    inter-cluster traffic x centroid distance (counted once per pair, at the later
    cluster's placement). Besides library placements, every level also considers a
    greedy compact carve of the free cells - a full compact tiling is not always
    possible (e.g. 7x8 with 8-cell clusters), and the carve guarantees completion while
    being scored honestly (it IS the leftover handler for the final cluster).
    """
    n_cells = rows * cols
    all_cells = frozenset((x, y) for y in range(rows) for x in range(cols))
    shape_info = []
    for cells in shapes:
        w = max(x for x, _ in cells) + 1
        h = max(y for _, y in cells) + 1
        shape_info.append((cells, _centroid(cells), _avg_pairwise(cells, model.distance), w, h))

    # cluster-level aggregates
    intra_w = []
    for cluster in clusters:
        tot = model.zero
        for i in range(len(cluster)):
            for j in range(i + 1, len(cluster)):
                tot += model.rows[cluster[i]][cluster[j]]
        intra_w.append(tot)
    Wtot = [[model.zero] * len(clusters) for _ in clusters]
    for c1 in range(len(clusters)):
        for c2 in range(c1 + 1, len(clusters)):
            tot = model.zero
            for u in clusters[c1]:
                ru = model.rows[u]
                for v in clusters[c2]:
                    tot += ru[v]
            Wtot[c1][c2] = Wtot[c2][c1] = tot

    def inter_score(c, cent, pack):
        s = 0.0
        for c2, fp in enumerate(pack):
            f2 = _centroid(fp)
            s += Wtot[c][c2] * model.distance(cent, f2)
        return s

    C = len(clusters[0])
    states = [(0.0, ())]
    for c in range(len(clusters)):
        nxt = []
        for score, pack in states:
            free = all_cells - frozenset().union(*pack) if pack else all_cells
            cands, seen = [], set()
            for cells, cent, avgd, w, h in shape_info:
                for dy in range(rows - h + 1):
                    for dx in range(cols - w + 1):
                        placed = frozenset((x + dx, y + dy) for x, y in cells)
                        if placed <= free and placed not in seen:
                            seen.add(placed)
                            # Legacy node CLI keeps its historical proxy; new core
                            # callers opt into centroids at the translated location.
                            actual_cent = _centroid(placed) if translated_centroids else cent
                            cands.append((placed, actual_cent, avgd))
            carve = _greedy_carve(free, C, model.distance)
            if carve not in seen:
                cands.append((carve, _centroid(carve), _avg_pairwise(carve, model.distance)))
            for placed, cent, avgd in cands:
                s = score + intra_w[c] * avgd + inter_score(c, cent, pack)
                nxt.append((s, pack + (placed,)))
        nxt.sort(key=lambda t: t[0])  # stable -> deterministic
        states = nxt[:beam]
        assert states, "packing failed despite the carve fallback"
    return [pack for _, pack in states]


# --------------------------------------------- steps 2+3: per-cluster assignment


def _two_opt_cluster(model, cell_of, cluster, placed=None):
    """Pairwise-swap hill climb within one cluster (full cost, or partial if placed)."""
    improved = True
    while improved:
        improved = False
        for i in range(len(cluster)):
            for j in range(i + 1, len(cluster)):
                u, v = cluster[i], cluster[j]
                model.set_positions(cell_of)
                d = model.swap_delta(u, v, placed=placed)
                if d < -model.epsilon:
                    cell_of[u], cell_of[v] = cell_of[v], cell_of[u]
                    improved = True


def assign_nodes(packing, clusters, model):
    """Greedy per-cluster assignment (traffic-degree order) + 2-opt; returns cell_of."""
    n = model.n
    cell_of = [None] * n
    placed = set()       # node ids placed so far (for the 2-opt partial-cost filter)
    used_cells = set()   # cells already taken (keeps the assignment a bijection)
    for ci, cluster in enumerate(clusters):
        cells = sorted(packing[ci])
        order = sorted(cluster, key=lambda u: (-sum(model.rows[u].values()), u))
        for u in order:
            best_cell, best_cost = None, None
            for cell in cells:
                if cell in used_cells:
                    continue
                cost = model.zero
                for w, wt in model.rows[u].items():
                    pw = cell_of[w]
                    if pw is not None:
                        cost += wt * model.distance(cell, pw)
                if best_cost is None or cost < best_cost:
                    best_cell, best_cost = cell, cost
            cell_of[u] = best_cell
            used_cells.add(best_cell)
            placed.add(u)
        # 2-opt within this cluster against everything placed so far
        _two_opt_cluster(model, cell_of, cluster, placed=placed)
    return cell_of


def se_refine(model, cell_of, clusters, se_nodes, rounds=4):
    """Targeted shared-expert refinement.

    Try each SE node on every cell currently held by its own cluster OR by one of its
    top-traffic partners' clusters (the window senders live there - this lets an SE
    node cross a cluster boundary when that truly wins), re-optimizing both affected
    clusters (2-opt) BEFORE judging - this unlocks the correlated multi-node moves
    pairwise descent cannot see (an SE move that looks bad alone can win after its
    senders adjust). Only true global improvements are kept. Returns (cell_of, cost).
    """
    cell_of = list(cell_of)
    model.set_positions(cell_of)
    best = model.total()
    if not se_nodes:
        return cell_of, best
    cluster_of = {n: c for c, cl in enumerate(clusters) for n in cl}
    for _ in range(rounds):
        improved = False
        for s in se_nodes:
            row = model.rows[s]
            top = sorted((u for u in row if row[u] > 0), key=lambda u: (-row[u], u))[:5]
            cand_cl = {cluster_of[s]} | {cluster_of[u] for u in top}
            for cell in sorted({cell_of[m] for c in cand_cl for m in clusters[c]}):
                if cell_of[s] == cell:
                    continue
                saved = list(cell_of)
                x = {c: n for n, c in enumerate(cell_of)}[cell]
                cell_of[s], cell_of[x] = cell_of[x], cell_of[s]
                for c in sorted({cluster_of[s], cluster_of[x]}):
                    _two_opt_cluster(model, cell_of, clusters[c])
                model.set_positions(cell_of)
                cost = model.total()
                if cost < best - model.epsilon:
                    best, improved = cost, True
                else:
                    cell_of[:] = saved
        if not improved:
            break
    return cell_of, best


# --------------------------------------- step 1b: cluster order on the grid


def optimize_cluster_order(packing, clusters, model):
    """Pick which cluster occupies which footprint (exhaustive for dp <= 8).

    The packing beam places clusters in index order and can only score a cluster
    against already-placed ones, so it systematically under-weights forward
    adjacency - exactly where the shared-expert windows live (each window spans
    the copy's cluster + the previous one, bumping the inter-cluster traffic of
    consecutive pairs). This phase re-optimizes the cluster -> footprint assignment
    at cluster granularity: intra traffic x footprint avg distance + inter-cluster
    traffic x centroid distance. Exhaustive over dp! permutations (5040 at dp=7);
    for larger dp, steepest descent over cluster swaps from several starts.
    """
    dp = len(clusters)
    foot_avgd = [_avg_pairwise(fp, model.distance) for fp in packing]
    foot_cent = [_centroid(fp) for fp in packing]
    intra_w = []
    for cluster in clusters:
        tot = model.zero
        for i in range(len(cluster)):
            for j in range(i + 1, len(cluster)):
                tot += model.rows[cluster[i]][cluster[j]]
        intra_w.append(tot)
    Wtot = [[model.zero] * dp for _ in range(dp)]
    for i in range(dp):
        for j in range(i + 1, dp):
            t = model.zero
            for u in clusters[i]:
                ru = model.rows[u]
                for v in clusters[j]:
                    t += ru[v]
            Wtot[i][j] = Wtot[j][i] = t

    def score(perm):
        s = sum(intra_w[i] * foot_avgd[perm[i]] for i in range(dp))
        for i in range(dp):
            ci = foot_cent[perm[i]]
            for j in range(i + 1, dp):
                cj = foot_cent[perm[j]]
                s += Wtot[i][j] * model.distance(ci, cj)
        return s

    if dp <= 8:
        best_perm = min(permutations(range(dp)), key=score)
    else:
        rng = random.Random(0)
        best_perm, best_s = None, None
        for _ in range(16):  # random restarts + steepest descent over pair swaps
            perm = list(range(dp))
            rng.shuffle(perm)
            s = score(perm)
            improved = True
            while improved:
                improved = False
                for i in range(dp):
                    for j in range(i + 1, dp):
                        perm[i], perm[j] = perm[j], perm[i]
                        s2 = score(perm)
                        if s2 < s - 1e-9:
                            s = s2
                            improved = True
                        else:
                            perm[i], perm[j] = perm[j], perm[i]
            if best_s is None or s < best_s:
                best_perm, best_s = list(perm), s
        best_perm = tuple(best_perm)
    return tuple(packing[best_perm[i]] for i in range(dp))


# --------------------------------------------------------- refinement: anneal


def descend(model):
    """Greedy descent: apply improving pair swaps until a full pass changes nothing."""
    n = model.n
    improved = True
    while improved:
        improved = False
        for u in range(n):
            for v in range(u + 1, n):
                d = model.swap_delta(u, v)
                if d < -model.epsilon:
                    model.swap(u, v)
                    improved = True


def _cluster_swap(model, ca, cb):
    """Exchange the cells of two whole clusters (C pair swaps)."""
    for k in range(len(ca)):
        model.swap(ca[k], cb[k])


def _cluster_swap_delta(model, ca, cb):
    """Exact delta of exchanging the cells of two whole clusters (nothing applied).

    Applies the C pair swaps while summing their sequential (always-exact) deltas,
    then swaps the same pairs back to restore the state.
    """
    delta = model.zero
    for k in range(len(ca)):
        u, v = ca[k], cb[k]
        delta += model.swap_delta(u, v)
        model.swap(u, v)
    _cluster_swap(model, ca, cb)  # undo (swaps are involutions)
    return delta


def anneal(model, cell_of, iters, rng, clusters=None, cluster_prob=0.15):
    """Seeded SA with pair swaps + whole-cluster swaps; returns (best_cost, positions).

    Cluster swaps (exchange the cells of two entire clusters as ONE move) let the
    search cross cluster-arrangement barriers that single pair swaps cannot: any
    pair swap that breaks cluster compactness costs far more intra traffic than
    it gains, so plain SA is stuck with the construction's cluster arrangement.
    """
    model.set_positions(cell_of)
    cur = model.total()
    best, best_pos = cur, list(model.pos)
    if iters > 0:
        samples = []
        for _ in range(200):
            u = rng.randrange(model.n)
            v = rng.randrange(model.n)
            if u != v:
                samples.append(abs(model.swap_delta(u, v)))
        if clusters and len(clusters) > 1:
            for _ in range(50):
                a = rng.randrange(len(clusters))
                b = rng.randrange(len(clusters))
                if a != b:
                    samples.append(abs(_cluster_swap_delta(model, clusters[a],
                                                           clusters[b])))
        samples.sort()
        t0 = samples[len(samples) // 2] if samples else 1.0
        t0 = max(t0, 1e-9)
        alpha = 1e-4 ** (1.0 / iters)  # cool T0 -> T0 * 1e-4
        t = t0
        for _ in range(iters):
            if clusters and len(clusters) > 1 and rng.random() < cluster_prob:
                a = rng.randrange(len(clusters))
                b = rng.randrange(len(clusters))
                if a != b:
                    d = _cluster_swap_delta(model, clusters[a], clusters[b])
                    if d <= 0.0 or (t > 1e-300 and rng.random() < math.exp(-d / t)):
                        _cluster_swap(model, clusters[a], clusters[b])
                        cur += d
                        if cur < best - model.epsilon:
                            best, best_pos = cur, list(model.pos)
            else:
                u = rng.randrange(model.n)
                v = rng.randrange(model.n)
                if u != v:
                    d = model.swap_delta(u, v)
                    if d <= 0.0 or (t > 1e-300 and rng.random() < math.exp(-d / t)):
                        model.swap(u, v)
                        cur += d
                        if cur < best - model.epsilon:
                            best, best_pos = cur, list(model.pos)
            t *= alpha
    model.set_positions(best_pos)
    descend(model)
    return model.total(), list(model.pos)


@dataclass(frozen=True)
class PlacementSearchResult:
    """Reusable search output; constructions and refined placements are retained."""
    best_cost: int | float
    best_positions: tuple
    candidates: tuple
    sa_iterations: int


def search_placements(model, clusters, rows, cols, *, beam=32, top_k=4,
                      sa_iters=120000, compact_factor=1.20, seed=42,
                      se_nodes=(), logger=print, search_label="",
                      candidate_score=None, translated_centroids=False, strict_budget=False):
    """Search on node-grid cells without files, UID rules, or a wrapper run.

    Defaults preserve the existing CLI pipeline and seeded choices. Core callers
    can use physical spacing, exact-integer weights, corrected translated packing
    centroids, and an exact endpoint-aware construction ranking callback. Shapes
    remain a node-grid compactness heuristic, not a physical placement constraint.
    """
    for name, value in (("rows", rows), ("cols", cols), ("beam", beam), ("top_k", top_k)):
        if type(value) is not int or value <= 0:
            raise ValueError(f"{name} must be a positive integer")
    if type(sa_iters) is not int or sa_iters < 0:
        raise ValueError("sa_iters must be a nonnegative integer")
    if type(seed) is not int:
        raise ValueError("seed must be an integer")
    if (isinstance(compact_factor, bool) or not isinstance(compact_factor, (int, float)) or
            not math.isfinite(compact_factor) or compact_factor <= 0):
        raise ValueError("compact_factor must be a positive finite number")
    if rows * cols != model.n:
        raise ValueError("node-grid size must equal model.n")
    if not clusters or not clusters[0]:
        raise ValueError("clusters must be nonempty")
    members = [node for cluster in clusters for node in cluster]
    if (any(type(node) is not int for node in members) or
            sorted(members) != list(range(model.n)) or
            any(len(cluster) != len(clusters[0]) for cluster in clusters)):
        raise ValueError("clusters must be an equal-sized partition of all node IDs")
    if any(type(node) is not int or not 0 <= node < model.n for node in se_nodes):
        raise ValueError("se_nodes must be valid node IDs")

    def emit(message):
        if logger is not None:
            logger(message)

    C = len(clusters[0])
    shapes = build_shape_library(C, rows, cols, compact_factor=compact_factor)
    emit(f"[shapes] C={C}: {len(shapes)} compact shapes for the {rows}x{cols} grid" + search_label)
    packings = pack_clusters(clusters, shapes, rows, cols, model, beam,
                             translated_centroids=translated_centroids)
    emit(f"[pack]   {len(packings)} packings in beam (width {beam})")
    scored = []
    for pack in packings:
        pack = optimize_cluster_order(pack, clusters, model)
        cell_of = assign_nodes(pack, clusters, model)
        model.set_positions(cell_of)
        scored.append((model.total(), pack, cell_of))
    scored.sort(key=(lambda t: candidate_score(t[2])) if candidate_score else (lambda t: t[0]))
    scored = scored[:max(1, top_k)]
    emit(f"[assign] cluster order optimized + nodes assigned; "
         f"top {len(scored)} construction(s): best cost {scored[0][0]:.0f}")
    candidates = [tuple(cell_of) for _, _, cell_of in scored]
    # Preserve legacy CLI allocation, including its one-iteration minimum.
    # Core callers opt into a strict total budget, which also permits zero.
    per_run = max(1, sa_iters // len(scored))
    if strict_budget:
        quotient, remainder = divmod(sa_iters, len(scored))
        budgets = [quotient + (index < remainder) for index in range(len(scored))]
    else:
        budgets = [per_run] * len(scored)
    best_cost, best_pos = None, None
    for k, (_, pack, cell_of) in enumerate(scored):
        rng = random.Random(seed + k)
        cost, pos = anneal(model, cell_of, budgets[k], rng, clusters=clusters)
        pos, cost = se_refine(model, pos, clusters, se_nodes)
        candidates.append(tuple(pos))
        if best_cost is None or cost < best_cost:
            best_cost, best_pos = cost, pos
    allocation = (f"{len(scored)} run(s), {sum(budgets)} total iters" if strict_budget
                  else f"{len(scored)} run(s) x {per_run} iters")
    emit(f"[anneal] {allocation} "
         f"(pair + cluster swaps) + SE refinement: best search cost {best_cost:.0f}")
    return PlacementSearchResult(best_cost, tuple(best_pos), tuple(candidates),
                                 sum(budgets))


# ---------------------------------------------------------------------- report


def report(Wcls, se_nodes, model, cell_of, rows, cols, clusters):
    """Print the per-class cost table, per-cluster averages, and the placement grid."""
    def cls_stats(pairs, pos):
        packets = sum(pairs.values())
        cost = 0.0
        for (s, d), w in pairs.items():
            ps, pd = pos[s], pos[d]
            cost += w * (abs(ps[0] - pd[0]) + abs(ps[1] - pd[1]))
        return packets, cost, (cost / packets if packets else 0.0)

    # split the a2a class toward the shared-expert copy nodes (approximate: those nodes
    # also receive routed-expert traffic; the split shows where the copy-node pull sits)
    classes = {}
    for cls, pairs in Wcls.items():
        if cls == "a2a" and se_nodes:
            to_se = {p: w for p, w in pairs.items() if p[1] in se_nodes}
            rest = {p: w for p, w in pairs.items() if p[1] not in se_nodes}
            classes["a2a_to_se"] = to_se
            classes["a2a_other"] = rest
        else:
            classes[cls] = pairs

    ident = {nid: (nid % cols, nid // cols) for nid in range(model.n)}
    print("\n%-12s %10s %12s %12s %14s %14s" %
          ("class", "packets", "avg_id", "avg_opt", "cost_id", "cost_opt"))
    for cls in sorted(classes):
        pairs = classes[cls]
        if not pairs:
            continue
        p_id, c_id, a_id = cls_stats(pairs, ident)
        p_op, c_op, a_op = cls_stats(pairs, cell_of)
        print("%-12s %10d %12.3f %12.3f %14.0f %14.0f" %
              (cls, p_op, a_id, a_op, c_id, c_op))

    if se_nodes:
        print("\nshared-expert window quality (window senders = pairs carrying >= 70%"
              " of the max traffic toward that copy - the a2a_to_se class above also"
              " contains routed-expert traffic to those nodes, which drowns it):")
        for s in se_nodes:
            ws = {u: model.rows[u][s] for u in range(model.n)
                  if u != s and model.rows[u][s] > 0}
            if not ws:
                continue
            senders = [u for u, w in ws.items() if w >= 0.7 * max(ws.values())]
            d_id = sum(abs(ident[u][0] - ident[s][0]) + abs(ident[u][1] - ident[s][1])
                       for u in senders) / len(senders)
            d_op = sum(abs(cell_of[u][0] - cell_of[s][0]) + abs(cell_of[u][1] - cell_of[s][1])
                       for u in senders) / len(senders)
            print("  SE node %2d: %2d window senders, avg dist %6.3f -> %6.3f"
                  % (s, len(senders), d_id, d_op))

    print("\nper-cluster weighted avg intra distance (identity -> optimized):")
    for c, cluster in enumerate(clusters):
        tot = 0.0
        cid = cop = 0.0
        for i in range(len(cluster)):
            for j in range(i + 1, len(cluster)):
                u, v = cluster[i], cluster[j]
                w = model.rows[u][v]
                if w <= 0:
                    continue
                pu, pv = ident[u], ident[v]
                cid += w * (abs(pu[0] - pv[0]) + abs(pu[1] - pv[1]))
                qu, qv = cell_of[u], cell_of[v]
                cop += w * (abs(qu[0] - qv[0]) + abs(qu[1] - qv[1]))
                tot += w
        if tot > 0:
            print("  cluster %d: %8.3f -> %8.3f" % (c, cid / tot, cop / tot))

    at = {}
    for nid, cell in enumerate(cell_of):
        at[cell] = nid
    print("\noptimized placement (rows x cols, node ids):")
    for y in range(rows):
        print("  " + " ".join("%3d" % at[(x, y)] for x in range(cols)))


# ---------------------------------------------------------------------- diagram


def _hsl_hex(h, s, l):
    """h in [0,360), s/l in [0,1] -> "#rrggbb" (no color dependencies)."""
    def f(n):
        k = (n + h / 30) % 12
        a = s * min(l, 1 - l)
        return l - a * max(-1, min(k - 3, 9 - k, 1))

    r, g, b = (int(255 * f(i)) for i in (0, 8, 4))
    return f"#{r:02x}{g:02x}{b:02x}"


def write_grid_svg(out_path, rows, cols, cell_of, clusters, se_nodes, cost_opt):
    """Write the placement diagram as SVG (no external dependencies).

    One square per grid cell, node id inside (+'SE' on shared-expert copies), fill
    colored by dp_attn cluster, red border on shared-expert copy nodes.
    """
    cell, margin, top = 64, 16, 84
    width = 2 * margin + cols * cell
    height = top + rows * cell + margin
    cluster_of = {n: c for c, cluster in enumerate(clusters) for n in cluster}
    se = set(se_nodes)
    at = {cell: nid for nid, cell in enumerate(cell_of)}

    parts = ['<svg xmlns="http://www.w3.org/2000/svg" '
             f'width="{width}" height="{height}" font-family="Consolas,monospace">',
             f'<rect width="{width}" height="{height}" fill="white"/>',
             f'<text x="{margin}" y="28" font-size="18">placement {cols}x{rows}, '
             f'cost {cost_opt:.0f} packet-hops</text>',
             f'<text x="{margin}" y="50" font-size="13" fill="#444">fill = '
             f'dp_attn cluster, red border = shared-expert copy node</text>']
    n_clusters = len(clusters)
    for y in range(rows):
        for x in range(cols):
            nid = at[(x, y)]
            color = _hsl_hex(cluster_of[nid] * 360.0 / max(1, n_clusters), 0.65, 0.72)
            px, py = margin + x * cell, top + y * cell
            parts.append(
                f'<rect x="{px}" y="{py}" width="{cell - 2}" height="{cell - 2}" '
                f'fill="{color}" stroke="{"#c00000" if nid in se else "#333"}" '
                f'stroke-width="{3 if nid in se else 1}" rx="4"/>')
            label = f"{nid} SE" if nid in se else str(nid)
            parts.append(
                f'<text x="{px + cell // 2}" y="{py + cell // 2 - 2}" font-size="17" '
                f'text-anchor="middle">{label}</text>')
            parts.append(
                f'<text x="{px + cell // 2}" y="{py + cell // 2 + 15}" font-size="10" '
                f'text-anchor="middle" fill="#222">c{cluster_of[nid]}</text>')
    parts.append('</svg>')
    Path(out_path).write_text("\n".join(parts) + "\n", encoding="utf-8")


# ------------------------------------------------------------------------ main


def main():
    ap = argparse.ArgumentParser(
        description="Optimize WSE node -> NoC grid placement (see opt_map.md)")
    ap.add_argument("--dag", default="dag/wafer56_decode0.dag",
                    help="adapter DAG (OP/DEP lines), traffic source; default matches "
                         "node_schedule.py's standalone --out for the reference config")
    ap.add_argument("--system_config",
                    default="../wse-workload-generator/configs/system.json")
    ap.add_argument("--section", default="decode", choices=["decode", "prefill"])
    ap.add_argument("--out", default="results/map_opt/mapping.json")
    ap.add_argument("--beam", type=int, default=32, help="step-1 beam width")
    ap.add_argument("--top_k", type=int, default=4, help="packings refined by annealing")
    ap.add_argument("--sa_iters", type=int, default=120000, help="total SA move budget")
    ap.add_argument("--compact_factor", type=float, default=1.20,
                    help="shape-library compactness threshold (x best rectangle avg)")
    ap.add_argument("--se_weight", type=float, default=1.0,
                    help="multiply traffic toward/from shared-expert copies in the "
                         "SEARCH objective (report and mapping.json costs always use "
                         "the pristine traffic)")
    ap.add_argument("--seed", type=int, default=42)
    args = ap.parse_args()

    cfg = json.loads(Path(args.system_config).read_text(encoding="utf-8"))[args.section]
    num_nodes = cfg["num_nodes"]
    rows, cols = cfg["node_grid"]
    C = cfg["tp_attn"] * cfg["sp"]
    dp = cfg["dp_attn"]
    assert rows * cols == num_nodes, "node_grid product must equal num_nodes"
    assert dp * C == num_nodes, "dp_attn * tp_attn * sp must equal num_nodes"
    clusters = [list(range(c * C, (c + 1) * C)) for c in range(dp)]
    n_red = cfg.get("n_redundant_shared_exp", 0)
    se_nodes = [i * (num_nodes // n_red) for i in range(n_red)] \
        if n_red > 0 and num_nodes % n_red == 0 else []

    W, Wcls = parse_dag(args.dag)
    worst = max(max(s, d) for s, d in W)
    assert worst < num_nodes, f"DAG references node {worst} >= num_nodes {num_nodes}"

    model = CostModel(W, num_nodes)          # pristine: reporting + output costs
    opt_model = model
    if args.se_weight != 1.0 and se_nodes:
        Ww = defaultdict(int)
        se = set(se_nodes)
        for (s, d), w in W.items():
            Ww[(s, d)] = w * (args.se_weight if (s in se or d in se) else 1.0)
        opt_model = CostModel(Ww, num_nodes)
    search = search_placements(
        opt_model, clusters, rows, cols, beam=args.beam, top_k=args.top_k,
        sa_iters=args.sa_iters, compact_factor=args.compact_factor, seed=args.seed,
        se_nodes=se_nodes, search_label=(f" (SE weight {args.se_weight}x in search)"
                                       if opt_model is not model else ""))
    best_cost, best_pos = search.best_cost, search.best_positions

    assert sorted(best_pos) == sorted(
        (x, y) for y in range(rows) for x in range(cols)), \
        "internal error: final placement is not a bijection onto the grid"

    cell_of = list(best_pos)
    ident_pos = [(nid % cols, nid // cols) for nid in range(num_nodes)]
    model.set_positions(ident_pos)
    cost_ident = model.total()
    model.set_positions(best_pos)
    cost_opt = model.total()  # true cost on the pristine traffic

    print(f"\n[total]  packets {sum(W.values())}, "
          f"cost {cost_ident:.0f} -> {cost_opt:.0f} "
          f"({100 * (cost_ident - cost_opt) / cost_ident:.1f}% packet-hops saved)")

    report(Wcls, se_nodes, model, cell_of, rows, cols, clusters)

    out = {
        "tool": "mapping_optimizer",
        "dag": str(args.dag),
        "system_config": str(args.system_config),
        "section": args.section,
        "grid": {"rows": rows, "cols": cols},
        "num_nodes": num_nodes,
        "cluster_size": C,
        "params": {"beam": args.beam, "top_k": args.top_k,
                   "sa_iters": args.sa_iters, "seed": args.seed},
        "cost_identity": cost_ident,
        "cost_optimized": cost_opt,
        "positions": {str(nid): [cell_of[nid][0], cell_of[nid][1]]
                      for nid in range(num_nodes)},
    }
    out_dir = Path(args.out).parent
    out_dir.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text(json.dumps(out, indent=2) + "\n", encoding="utf-8")
    print(f"[out]    {args.out}")
    svg_path = str(Path(args.out).with_suffix(".svg"))
    write_grid_svg(svg_path, rows, cols, cell_of, clusters, se_nodes, cost_opt)
    print(f"[out]    {svg_path}")


if __name__ == "__main__":
    main()

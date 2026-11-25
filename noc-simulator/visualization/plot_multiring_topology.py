#!/usr/bin/env python3
"""Render a multi-ring system (system.cfg + ESL manyring exports) to one HTML file.

Each distinct die type gets its own interactive SVG view:
  * dies with ConnectPoints (DV200 bottom): H rings as horizontal racetracks,
    V rings as vertical racetracks, every ConnectPoint at the crossing of its
    H and V ring; CSs are placed along each ring proportional to link latency
    between the ConnectPoint anchors;
  * dies without ConnectPoints (DV200 top): the rings as stacked racetracks.
Devices sit next to the CS of each of their NIs; inter-die links are shown
on the gateway ports.

Usage: python3 visualization/plot_multiring_topology.py [system.cfg] [out.html]
(default: data/dv200/system.cfg -> visualization/dv200_topology.html)
"""
import json
import os
import re
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


# ------------------------------------------------------------------ parsing

def parse_ring(path: Path):
    cs_num, nodes, links = 0, [], {}
    for line in path.read_text().splitlines():
        t = line.split("#")[0].replace("(", " ").replace(")", " ").split()
        if not t:
            continue
        if t[0] == "CS_NUM":
            cs_num = int(t[1])
        elif t[0] == "Node_list":
            nodes = [int(x) for x in t[1:]]
        elif t[0] == "Link":
            a, b, lat = int(t[2]), int(t[5]), int(t[7])
            links[(a, b)] = lat
    order = nodes or list(range(cs_num))
    lat = []  # latency from order[i] to order[i+1]
    for i, cs in enumerate(order):
        nxt = order[(i + 1) % len(order)]
        lat.append(links.get((cs, nxt), links.get((nxt, cs), 1)))
    return {"cs": cs_num, "order": order, "lat": lat}


def parse_manyring(path: Path):
    d = {"rings": 0, "hrings": 0, "cps": [], "devs": [], "groups": {}, "notes": {}, "swapMain": []}
    for line in path.read_text().splitlines():
        for cs, what in re.findall(r"CS(\d+)\s+for\s+(\w+)", line):
            d["notes"][int(cs)] = what
        t = line.split("#")[0].split()
        if not t:
            continue
        k = t[0]
        if k == "ring_cnt":
            d["rings"] = int(t[1])
        elif k == "Hring_cnt":
            d["hrings"] = int(t[1])
        elif k == "swapMainRing":
            d["swapMain"] = [int(x) for x in t[1:]]
        elif k == "portIdGroup":
            for p in t[2:]:
                d["groups"][int(p, 0)] = int(t[1])
        elif k == "ConnectPoint":
            d["cps"].append({"a": [int(t[1]), int(t[2])], "b": [int(t[4]), int(t[5])],
                             "slots": [t[3], t[6]], "cfg": Path(t[7]).stem})
        elif k == "ConnectDev":
            tok = t[3:-1]
            legs = []
            for leg in range(len(tok) // 12):
                r, c, s = tok[leg * 12: leg * 12 + 3]
                legs.append([int(r), int(c), s])
            d["devs"].append({"kind": t[1], "port": int(t[2], 0), "legs": legs, "cfg": Path(t[-1]).stem})
    d["ringParams"] = [parse_ring(path.parent / f"Network_parameter{r}.csv") for r in range(d["rings"])]
    return d


def parse_system(path: Path):
    sysd = {"dies": [], "links": [], "roles": {}, "dio3d": None, "sllc": None}
    for line in path.read_text().splitlines():
        t = line.split("#")[0].split()
        if not t:
            continue
        if t[0] == "die":
            sysd["dies"].append({"id": int(t[1]), "name": t[2], "manyring": str((path.parent / t[3]).resolve()),
                                 "ghz": float(t[4]), "flit": int(t[5]), "top": "top" in t[7:]})
        elif t[0] == "link":
            kind = "3dio"
            io_port = None
            for opt in t[6:]:
                if opt.startswith("type="):
                    kind = opt.split("=", 1)[1]
                elif opt.startswith("io="):
                    io_port = int(opt.split("=", 1)[1], 0)
            entry = {"name": t[1], "kind": kind, "dieA": int(t[2]),
                     "portsA": [int(x, 0) for x in t[3].split(",")],
                     "dieB": int(t[4]), "portsB": [int(x, 0) for x in t[5].split(",")]}
            if io_port is not None:
                entry["io"] = io_port
            sysd["links"].append(entry)
        elif t[0] == "role":
            sysd["roles"][t[1]] = t[2]
        elif t[0] in ("3dio", "sllc"):
            cfg = {}
            for kv in (path.parent / t[1]).read_text().splitlines():
                kv = kv.split("#")[0].split()
                if len(kv) == 2:
                    cfg[kv[0]] = kv[1]
            sysd["dio3d" if t[0] == "3dio" else "sllc"] = cfg
    return sysd


# ------------------------------------------------------------------ layout

class Rect:
    """Axis-aligned ring outline; perimeter parameter runs clockwise from the top-left corner."""

    def __init__(self, x0, y0, x1, y1):
        self.x0, self.y0, self.x1, self.y1 = x0, y0, x1, y1
        self.w, self.h = x1 - x0, y1 - y0
        self.P = 2 * (self.w + self.h)

    def param(self, x, y):
        if abs(y - self.y0) < 1e-6:
            return x - self.x0
        if abs(x - self.x1) < 1e-6:
            return self.w + (y - self.y0)
        if abs(y - self.y1) < 1e-6:
            return self.w + self.h + (self.x1 - x)
        return 2 * self.w + self.h + (self.y1 - y)

    def point(self, p):
        p %= self.P
        if p <= self.w:
            return self.x0 + p, self.y0, (0, -1)
        p -= self.w
        if p <= self.h:
            return self.x1, self.y0 + p, (1, 0)
        p -= self.h
        if p <= self.w:
            return self.x1 - p, self.y1, (0, 1)
        p -= self.w
        return self.x0, self.y1 - p, (-1, 0)


def split_legs(seq):
    """seq: partners of the anchors in CS order. Returns (rotation, ok) so that the
    rotated sequence is first-half + reversed first-half (a racetrack)."""
    n = len(seq)
    if n == 0 or n % 2:
        return 0, False
    for r in range(n):
        s = seq[r:] + seq[:r]
        if s[: n // 2] == list(reversed(s[n // 2:])):
            return r, True
    return 0, False


def place_on_ring(ring, rect, anchors, start=0.0):
    """anchors: {cs_position_index: perimeter_param}. Returns [(x, y, normal)] per position."""
    n = len(ring["order"])
    lat = ring["lat"]
    total = sum(lat)
    if len(anchors) < 2:
        cum, out = 0, []
        base = next(iter(anchors.values())) if anchors else start
        for i in range(n):
            out.append(rect.point(base + cum / total * rect.P))
            cum += lat[i]
        return out
    keys = sorted(anchors)
    # direction: do anchor params increase clockwise in CS order?
    votes = 0
    for i, k in enumerate(keys):
        a, b = anchors[k], anchors[keys[(i + 1) % len(keys)]]
        d = (b - a) % rect.P
        votes += 1 if d < rect.P / 2 else -1
    sign = 1 if votes >= 0 else -1
    pos = [None] * n
    for i, k in enumerate(keys):
        k2 = keys[(i + 1) % len(keys)]
        a, b = anchors[k], anchors[k2]
        span = ((b - a) % rect.P) if sign > 0 else -((a - b) % rect.P)
        steps = (k2 - k) % n or n
        seg_lat = [lat[(k + j) % n] for j in range(steps)]
        tot = sum(seg_lat) or 1
        cum = 0
        for j in range(steps):
            pos[(k + j) % n] = a + span * cum / tot
            cum += seg_lat[j]
    return [rect.point(p) for p in pos]


def layout_grid(mr):
    """H/V grid layout for dies whose H rings and V rings are joined by ConnectPoints."""
    H = mr["hrings"]
    rings = mr["ringParams"]
    R = len(rings)
    vlist = list(range(H, R))
    # anchors per ring: list of (cs, partner ring, cp index)
    anch = defaultdict(list)
    for i, cp in enumerate(mr["cps"]):
        (ra, ca), (rb, cb) = cp["a"], cp["b"]
        anch[ra].append((ca, rb, i))
        anch[rb].append((cb, ra, i))
    leg = {}  # (ring, cp index) -> 0/1
    for r in range(R):
        pos_of = {cs: k for k, cs in enumerate(rings[r]["order"])}
        a = sorted(anch[r], key=lambda x: pos_of[x[0]])
        seq = [p for _, p, _ in a]
        rot, ok = split_legs(seq)
        if not ok:
            raise SystemExit(f"ring {r}: ConnectPoints are not arranged as a racetrack; grid layout not applicable")
        a = a[rot:] + a[:rot]
        for k, (_, _, i) in enumerate(a):
            leg[(r, i)] = 0 if k < len(a) // 2 else 1

    # band order: H rings by pair (h//2), V rings by pair ((v-H)//2)
    g, pitch_x, pitch_y, margin = 13, 128, 132, 110
    ncol = (len(vlist) + 1) // 2
    nrow = (H + 1) // 2
    X = lambda band: margin + 40 + band * pitch_x
    Y = lambda band: margin + 30 + band * pitch_y
    vx = {}
    for v in vlist:
        b, odd = (v - H) // 2, (v - H) % 2
        base = X(b) + (g if odd else -3 * g)
        vx[v] = (base, base + 2 * g)  # leg0 = left edge, leg1 = right edge
    hy = {}
    for h in range(H):
        b, odd = h // 2, h % 2
        base = Y(b) + (g if odd else -3 * g)
        hy[h] = (base, base + 2 * g)  # leg0 = top edge, leg1 = bottom edge
    xmin = min(x for p in vx.values() for x in p) - 34
    xmax = max(x for p in vx.values() for x in p) + 34
    ymin = min(y for p in hy.values() for y in p) - 34
    ymax = max(y for p in hy.values() for y in p) + 34
    rects = {}
    for h in range(H):
        d = 6 if h % 2 else 0
        rects[h] = Rect(xmin - d, hy[h][0], xmax + d, hy[h][1])
    for v in vlist:
        d = 6 if (v - H) % 2 else 0
        rects[v] = Rect(vx[v][0], ymin - d, vx[v][1], ymax + d)

    cp_xy = []
    for i, cp in enumerate(mr["cps"]):
        (ra, _), (rb, _) = cp["a"], cp["b"]
        h, v = (ra, rb) if ra < H else (rb, ra)
        cp_xy.append((vx[v][leg[(v, i)]], hy[h][leg[(h, i)]]))

    placed = {}
    for r in range(R):
        pos_of = {cs: k for k, cs in enumerate(rings[r]["order"])}
        anchors = {pos_of[cs]: rects[r].param(*cp_xy[i]) for cs, _, i in anch[r]}
        placed[r] = place_on_ring(rings[r], rects[r], anchors)
    width = xmax + margin
    height = ymax + margin
    return rects, placed, cp_xy, width, height


def layout_stacked(mr):
    rings = mr["ringParams"]
    rects, placed = {}, {}
    w, h, gap, margin = 900, 120, 120, 90
    for r, ring in enumerate(rings):
        y0 = margin + r * (h + gap)
        rects[r] = Rect(margin, y0, margin + w, y0 + h)
        # start CS 0 a little past the corner so its label stays clear of the bend
        placed[r] = place_on_ring(ring, rects[r], {}, start=24)
    return rects, placed, [], margin * 2 + w, margin * 2 + len(rings) * (h + gap) - gap


# ------------------------------------------------------------------ model

def build_die_view(mr, die_ids, sysd):
    grid = bool(mr["cps"])
    rects, placed, cp_xy, W, Hh = layout_grid(mr) if grid else layout_stacked(mr)
    rings = mr["ringParams"]
    H = mr["hrings"]
    view = {"grid": grid, "width": round(W), "height": round(Hh), "rings": [], "cs": [], "devs": [], "cps": [],
            "dies": die_ids}
    ni_at = {}  # (ring, cs) -> label of what sits there
    for r, ring in enumerate(rings):
        rc = rects[r]
        kind = "H" if r < H else "V"
        if not grid:
            kind = "R"
        view["rings"].append({"id": r, "kind": kind, "x": rc.x0, "y": rc.y0, "w": rc.w, "h": rc.h,
                              "csNum": ring["cs"], "loop": sum(ring["lat"]),
                              "swapMain": r in mr["swapMain"]})
        n = len(ring["order"])
        for k, cs in enumerate(ring["order"]):
            x, y, nrm = placed[r][k]
            view["cs"].append({"ring": r, "cs": cs, "x": round(x, 1), "y": round(y, 1),
                               "nx": nrm[0], "ny": nrm[1],
                               "latNext": ring["lat"][k], "latPrev": ring["lat"][(k - 1) % n],
                               "note": mr["notes"].get(cs, "") if not grid else ""})
    cs_index = {(c["ring"], c["cs"]): i for i, c in enumerate(view["cs"])}

    for i, cp in enumerate(mr["cps"]):
        x, y = cp_xy[i]
        view["cps"].append({"x": x, "y": y, "a": cp["a"], "b": cp["b"], "cfg": cp["cfg"],
                            "csA": cs_index[tuple(cp["a"])], "csB": cs_index[tuple(cp["b"])]})
        ni_at[tuple(cp["a"])] = ni_at[tuple(cp["b"])] = "RBRG"

    # inter-die links touching these dies (die ids of this view share one topology)
    link_of = defaultdict(list)
    for L in sysd["links"]:
        for side, other in (("A", "B"), ("B", "A")):
            if L["die" + side] in die_ids:
                for p in L["ports" + side]:
                    link_of[p].append({"name": L["name"], "kind": L.get("kind", "3dio"),
                                       "die": L["die" + side], "peerDie": L["die" + other],
                                       "peerPorts": L["ports" + other]})
    for d in mr["devs"]:
        legs = []
        for r, cs, slot in d["legs"]:
            ci = cs_index[(r, cs)]
            c = view["cs"][ci]
            off = 9 if slot == "UP" else 16
            legs.append({"ring": r, "cs": cs, "slot": slot, "csi": ci,
                         "x": round(c["x"] + c["nx"] * off, 1), "y": round(c["y"] + c["ny"] * off, 1)})
            ni_at[(r, cs)] = f"{d['kind']} 0x{d['port']:x}"
        view["devs"].append({"kind": d["kind"], "port": d["port"], "cfg": d["cfg"], "legs": legs,
                             "role": sysd["roles"].get(d["kind"], "other"),
                             "group": mr["groups"].get(d["port"]),
                             "links": link_of.get(d["port"], [])})
    for c in view["cs"]:
        c["ni"] = ni_at.get((c["ring"], c["cs"]), "")
    return view


def build_model(system_path: Path):
    sysd = parse_system(system_path)
    by_mr = defaultdict(list)
    for d in sysd["dies"]:
        by_mr[d["manyring"]].append(d)
    views = []
    for path, dies in by_mr.items():
        mr = parse_manyring(Path(path))
        v = build_die_view(mr, [d["id"] for d in dies], sysd)
        d0 = dies[0]
        v.update({"name": d0["name"], "ghz": d0["ghz"], "flit": d0["flit"], "top": d0["top"],
                  "source": os.path.relpath(path, system_path.parent),
                  "hrings": mr["hrings"], "ringCnt": mr["rings"], "swapMain": mr["swapMain"]})
        views.append(v)
    views.sort(key=lambda v: (not v["top"], v["dies"][0]))  # top die first, then bottom
    return {"system": system_path.parent.name, "views": views, "links": sysd["links"],
            "dio3d": sysd["dio3d"], "sllc": sysd["sllc"]}


def main():
    system = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "data" / "dv200" / "system.cfg"
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parent / "dv200_topology.html"
    model = build_model(system.resolve())
    template = (Path(__file__).parent / "multiring_topology_template.html").read_text()
    data = json.dumps(model, separators=(",", ":")).replace("</", "<\\/")
    out.write_text(template.replace("/*__MODEL__*/null", data))
    for v in model["views"]:
        print(f"{v['name']}: dies {v['dies']}, {v['ringCnt']} rings, {len(v['cs'])} CS, "
              f"{len(v['devs'])} devices, {len(v['cps'])} ConnectPoints")
    print(f"wrote {out}")


if __name__ == "__main__":
    main()

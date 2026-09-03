#!/usr/bin/env python3
"""Average sweep statistics across repeats (seeds) into one tidy CSV.

Every statistics_* file the simulator writes is named
  statistics_<Protocol>_<Topology>_<Routing>_<Arbiter>_<Generator>..._Rate<r>_Repeat<k>
and holds "key value" lines. This groups files by (topology, routing, injection
rate), averages the selected metrics over all repeats found, and emits one CSV
row per (topology, routing, rate) -- i.e. for each routing algorithm and
topology, one row per injection rate.

Usage:
  python3 aggregate_sweep.py --out sweep.csv RESULTS_DIR [RESULTS_DIR ...]
"""
import argparse
import csv
import glob
import os
import re
from collections import defaultdict

# statistics-file key -> CSV column name.
METRICS = {
    "averagePacketLatency": "avg_packet_latency",
    "averageNetworkLatency": "avg_network_latency",
    "jainFairnessAveragePacketLatency": "jain_avg_packet_latency",
    "jainFairnessMaxPacketLatency": "jain_max_packet_latency",
    "averageChannelLoad": "avg_channel_load",
    "maxChannelLoad": "max_channel_load",
}

NAME_RE = re.compile(r"^[^_]+_(?P<topo>[^_]+)_(?P<routing>.+?)_[A-Za-z]+Arbiter_")
RATE_RE = re.compile(r"_Rate([0-9.]+)$")
REPEAT_RE = re.compile(r"_Repeat\d+$")


def parse_stats(path):
    out = {}
    with open(path) as f:
        for line in f:
            parts = line.split()
            if len(parts) == 2:
                try:
                    out[parts[0]] = float(parts[1])
                except ValueError:
                    pass
    return out


def parse_name(filename):
    name = REPEAT_RE.sub("", filename[len("statistics_"):])  # drop _Repeat<k>
    rate, head = RATE_RE.search(name), NAME_RE.match(name)
    if not rate or not head:
        return None
    return head.group("topo"), head.group("routing"), float(rate.group(1))


def write_csv(path, cols, rows):
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=cols, extrasaction="ignore")
        w.writeheader()
        w.writerows(rows)


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("results", nargs="+",
                    help="results dir(s) holding statistics_* files")
    ap.add_argument("--out", help="write one combined CSV to this path")
    ap.add_argument("--outdir",
                    help="write one CSV per configuration (topology x routing) "
                         "into this directory")
    args = ap.parse_args()
    if not args.out and not args.outdir:
        args.out = "sweep_aggregated.csv"

    files = []
    for d in args.results:
        files += glob.glob(os.path.join(d, "statistics_*"))

    # (topo, routing, rate) -> metric key -> list of per-repeat values.
    acc = defaultdict(lambda: defaultdict(list))
    skipped = 0
    for path in files:
        key = parse_name(os.path.basename(path))
        if key is None:
            skipped += 1
            continue
        stats = parse_stats(path)
        for k in METRICS:
            if k in stats:
                acc[key][k].append(stats[k])

    rows = []
    for (topo, routing, rate), metrics in acc.items():
        row = {"topology": topo, "routing": routing, "injection_rate": rate,
               "num_repeats": max((len(v) for v in metrics.values()), default=0)}
        for k, col in METRICS.items():
            vals = metrics.get(k, [])
            row[col] = sum(vals) / len(vals) if vals else ""
        rows.append(row)
    rows.sort(key=lambda r: (r["topology"], r["routing"], r["injection_rate"]))
    metric_cols = list(METRICS.values())

    if args.out:  # one combined CSV
        cols = ["topology", "routing", "injection_rate"] + metric_cols + ["num_repeats"]
        write_csv(args.out, cols, rows)
        print("Wrote %d rows -> %s" % (len(rows), args.out))

    if args.outdir:  # one CSV per configuration (topology x routing)
        os.makedirs(args.outdir, exist_ok=True)
        cols = ["injection_rate"] + metric_cols + ["num_repeats"]
        groups = defaultdict(list)
        for r in rows:
            groups[(r["topology"], r["routing"])].append(r)
        for (topo, routing), grp in sorted(groups.items()):
            write_csv(os.path.join(args.outdir, "%s_%s.csv" % (topo, routing)),
                      cols, grp)
        print("Wrote %d per-config CSVs -> %s" % (len(groups), args.outdir))

    print("Read %d files%s"
          % (len(files), " (%d unparsed)" % skipped if skipped else ""))


if __name__ == "__main__":
    main()

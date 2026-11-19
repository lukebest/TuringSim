#!/usr/bin/env python3
"""Convert a topology file from the old HeadLine/NodeLine/EdgeLine format to
topology format version 2 (see README "Topology files").

    scripts/convert_topology.py OLD NEW [--name NAME]

NAME defaults to OLD's file name, which keeps output file names unchanged.
The result is written in the same form the simulator uses for the topology
copy in a results folder. Comment lines are kept, except those describing the
old record layout; any other unrecognised line is dropped with a warning.
"""
import argparse
import os
import sys
from collections import Counter

DIRECTIONS = {"East": "east", "North": "north", "West": "west", "South": "south"}
OLD_RECORDS = ("HeadLine", "NodeLine", "EdgeLine", "LineType")


def convert(lines, name):
    comments, nodes, links = [], {}, {}
    for number, raw in enumerate(lines, 1):
        line = raw.strip()
        if not line:
            continue
        if line.startswith("#"):
            if not any(record in line for record in OLD_RECORDS):
                comments.append(line)
            continue
        fields = line.split()
        if fields[0] == "HeadLine":
            continue  # the node count and grid size are derived
        if fields[0] == "NodeLine" and len(fields) == 5:
            node_id = int(fields[1])
            if node_id in nodes:
                sys.exit(f"line {number}: duplicate node id {node_id}")
            nodes[node_id] = (int(fields[2]), int(fields[3]), fields[4])
        elif fields[0] == "EdgeLine" and len(fields) == 4 and fields[2] in DIRECTIONS:
            port = (int(fields[1]), fields[2])
            if port in links:
                sys.exit(f"line {number}: node {port[0]} has two {port[1]} links")
            links[port] = int(fields[3])
        else:
            print(f"warning: line {number} dropped: {line}", file=sys.stderr)

    if sorted(nodes) != list(range(len(nodes))):
        sys.exit("node ids must be 0..n-1")

    # The most common role becomes the default (ties: alphabetical order).
    counts = Counter(role for _, _, role in nodes.values())
    default_role = min(counts, key=lambda role: (-counts[role], role))

    out = comments + [f"topology version=2 name={name}",
                      f"default node role={default_role}"]
    for node_id in range(len(nodes)):
        x, y, role = nodes[node_id]
        out.append(f"node id={node_id} x={x} y={y}" +
                   ("" if role == default_role else f" role={role}"))
    for node_id in range(len(nodes)):
        for old in DIRECTIONS:  # east, north, west, south: the simulator's order
            if (node_id, old) in links:
                out.append(f"link from={node_id} to={links[(node_id, old)]} "
                           f"direction={DIRECTIONS[old]}")
    return "\n".join(out) + "\n"


def main():
    parser = argparse.ArgumentParser(description="Convert an old topology file to format version 2.")
    parser.add_argument("old", help="topology file in the old HeadLine/NodeLine/EdgeLine format")
    parser.add_argument("new", help="output file (may be the same as OLD)")
    parser.add_argument("--name", help="topology name (default: OLD's file name)")
    args = parser.parse_args()

    with open(args.old, encoding="utf-8") as f:
        text = convert(f, args.name or os.path.basename(args.old))
    with open(args.new, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


if __name__ == "__main__":
    main()

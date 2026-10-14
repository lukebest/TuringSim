"""Streaming packet counts and exact Manhattan costs for core-level placement.

No operation names, dependency lists, or per-packet objects are retained. The
reader's temporary dictionary is keyed by packed endpoint pairs; persistent
traffic uses two uint64 arrays (16 payload bytes per distinct directed pair).
The cost model adds compact adjacency for O(incident pairs) swap deltas.

This is a traffic reader, not a complete DAG validator: dependency references,
cycles and named-UID uniqueness remain the adapter/TraceProtocol's responsibility.
"""

import argparse
from array import array
from bisect import bisect_left
from collections.abc import Mapping
from dataclasses import dataclass
import json
from pathlib import Path
import sys
import time

from placement import unique_json_object, validate_layout, validate_mapping

UINT32_LIMIT = 1 << 32
UINT64_MAX = (1 << 64) - 1


def _positive_integer(name, value):
    if type(value) is not int or value <= 0:
        raise ValueError(f"{name} must be a positive integer")


def _endpoint(value, size):
    if type(value) is not int or not 0 <= value < size:
        raise ValueError(f"endpoint {value!r} outside unit IDs 0..{size - 1}")


def _add_count(counts, key, amount):
    value = counts.get(key, 0) + amount
    if value > UINT64_MAX:
        raise ValueError("packet count per endpoint pair exceeds uint64 capacity")
    counts[key] = value


class PackedTraffic:
    """Read-only directed counts, ordered by (source, destination).

    Counts are uint64; endpoint IDs are uint32. Total counts and all cost
    arithmetic use Python integers, so totals/costs cannot silently overflow.
    """

    def __init__(self, size, packed_counts):
        _positive_integer("traffic size", size)
        if size > UINT32_LIMIT:
            raise ValueError("traffic size exceeds uint32 endpoint capacity")
        for key, count in packed_counts.items():
            if type(key) is not int or not 0 <= key <= UINT64_MAX:
                raise ValueError("invalid packed endpoint pair")
            _endpoint(key >> 32, size)
            _endpoint(key & (UINT32_LIMIT - 1), size)
            _positive_integer("packet count", count)
            if count > UINT64_MAX:
                raise ValueError("packet count per endpoint pair exceeds uint64 capacity")
        self.size = size
        self._keys = array("Q", sorted(packed_counts))
        self._counts = array("Q", (packed_counts[key] for key in self._keys))
        self.total_packets = sum(self._counts)

    @classmethod
    def from_pairs(cls, size, pairs):
        """Build from iterable ((source, destination), positive integer count)."""
        _positive_integer("traffic size", size)
        if size > UINT32_LIMIT:
            raise ValueError("traffic size exceeds uint32 endpoint capacity")
        counts = {}
        for (source, destination), count in pairs:
            _endpoint(source, size)
            _endpoint(destination, size)
            _positive_integer("packet count", count)
            _add_count(counts, (source << 32) | destination, count)
        return cls(size, counts)

    def __len__(self):
        return len(self._keys)

    def items(self):
        """Yield ((source, destination), count), without constructing a dictionary."""
        for key, count in zip(self._keys, self._counts):
            yield (key >> 32, key & (UINT32_LIMIT - 1)), count

    def weight(self, source, destination):
        _endpoint(source, self.size)
        _endpoint(destination, self.size)
        key = (source << 32) | destination
        index = bisect_left(self._keys, key)
        return self._counts[index] if index < len(self._keys) and self._keys[index] == key else 0

    @property
    def buffer_bytes(self):
        """Raw array payload, not total Python/process memory."""
        return sum(len(values) * values.itemsize for values in (self._keys, self._counts))

    @property
    def storage_bytes(self):
        """Allocated array sizes including headers/capacity, not process RSS."""
        return sys.getsizeof(self._keys) + sys.getsizeof(self._counts)


@dataclass(frozen=True)
class DAGTraffic:
    units: PackedTraffic
    nodes: PackedTraffic
    num_nodes: int
    cores_per_node: int
    op_count: int
    compute_ops: int
    barrier_ops: int
    dependency_lines: int
    numeric_ids: bool
    intra_node_packets: int
    inter_node_packets: int
    self_packets: int

    @property
    def packet_count(self):
        return self.units.total_packets

    def summary(self):
        return {
            "ops": self.op_count, "packets": self.packet_count,
            "compute_ops": self.compute_ops, "barrier_ops": self.barrier_ops,
            "dependency_lines": self.dependency_lines, "numeric_ids": self.numeric_ids,
            "unit_pairs": len(self.units), "node_pairs": len(self.nodes),
            "intra_node_packets": self.intra_node_packets,
            "inter_node_packets": self.inter_node_packets, "self_packets": self.self_packets,
            "traffic_buffer_bytes": self.units.buffer_bytes + self.nodes.buffer_bytes,
            "traffic_storage_bytes": self.units.storage_bytes + self.nodes.storage_bytes,
        }


def _decimal(token):
    digits = token[1:] if token.startswith(("+", "-")) else token
    if not digits or not digits.isascii() or not digits.isdecimal():
        raise ValueError(f"expected an integer, got {token!r}")
    return int(token)


def read_traffic(lines, num_nodes, cores_per_node, *, source="<stream>",
                 progress=None, progress_lines=1_000_000):
    """Consume one text-line iterator; count COMM records and inter-node pairs.

    DEP/DEPID bodies are skipped without tokenizing predecessors. Both formats
    are supported, but mixed formats and misplaced/unsupported headers fail.
    No-traffic input is valid and has cost zero. Self packets are retained in
    counts (cost zero), although normal core DAGs contract self-transfers.
    """
    _positive_integer("num_nodes", num_nodes)
    _positive_integer("cores_per_node", cores_per_node)
    _positive_integer("progress_lines", progress_lines)
    total = num_nodes * cores_per_node
    if total > UINT32_LIMIT:
        raise ValueError("unit count exceeds uint32 endpoint capacity")
    counts = {}
    op_count = compute_ops = barrier_ops = dependency_lines = packets = 0
    numeric = seen_record = False
    started = time.perf_counter()
    for lineno, line in enumerate(lines, 1):
        if progress is not None and lineno > 1 and (lineno - 1) % progress_lines == 0:
            progress({"lines": lineno - 1, "ops": op_count, "packets": packets,
                      "unit_pairs": len(counts), "elapsed_s": time.perf_counter() - started})
        parts = line.split(None, 1)
        if not parts or parts[0].startswith("#"):
            continue
        tag = parts[0]
        try:
            if tag == "DAG_IDS":
                if seen_record or len(parts) != 2 or parts[1].split() != ["1"]:
                    raise ValueError("invalid DAG_IDS header; expected DAG_IDS 1 before all records")
                numeric = seen_record = True
                continue
            seen_record = True
            if tag in ("DEP", "DEPID"):
                if tag != ("DEPID" if numeric else "DEP"):
                    raise ValueError("mixed DEP/DEPID formats")
                if len(parts) != 2 or not parts[1].strip():
                    raise ValueError("dependency record is missing its target")
                dependency_lines += 1
                continue
            if tag != "OP":
                raise ValueError(f"unknown DAG record {tag!r}")
            fields = parts[1].split() if len(parts) == 2 else []
            if len(fields) < 2:
                raise ValueError("OP needs a name and an operation type")
            kind = fields[1]
            if kind == "COMM":
                if len(fields) != 4:
                    raise ValueError("COMM needs exactly source and destination endpoints")
                src, dst = _decimal(fields[2]), _decimal(fields[3])
                _endpoint(src, total)
                _endpoint(dst, total)
                _add_count(counts, (src << 32) | dst, 1)
                packets += 1
            elif kind == "COMPUTE":
                if len(fields) != 3 or not 0 <= _decimal(fields[2]) < (1 << 63):
                    raise ValueError("COMPUTE needs one nonnegative signed-64-bit cycle count")
                compute_ops += 1
            elif kind == "BARRIER":
                if len(fields) != 2:
                    raise ValueError("BARRIER takes no arguments")
                barrier_ops += 1
            else:
                raise ValueError(f"unsupported operation type {kind!r}")
            op_count += 1
        except ValueError as exc:
            raise ValueError(f"{source}:{lineno}: {exc}") from None

    units = PackedTraffic(total, counts)
    del counts  # release the large temporary lookup before building other data
    node_counts = {}
    intra = inter = self_packets = 0
    for (src, dst), count in units.items():
        if src == dst:
            self_packets += count
        source_node, destination_node = src // cores_per_node, dst // cores_per_node
        if source_node == destination_node:
            intra += count
        else:
            inter += count
            _add_count(node_counts, (source_node << 32) | destination_node, count)
    nodes = PackedTraffic(num_nodes, node_counts)
    return DAGTraffic(units, nodes, num_nodes, cores_per_node, op_count,
                      compute_ops, barrier_ops, dependency_lines, numeric,
                      intra, inter, self_packets)


def read_dag_traffic(path, num_nodes, cores_per_node, **kwargs):
    with open(path, "r", encoding="utf-8") as lines:
        return read_traffic(lines, num_nodes, cores_per_node, source=str(path), **kwargs)


class PacketHopCostModel:
    """Exact directed packet-hop cost, with compact incident-pair adjacency.

    Each non-self directed pair appears once at each endpoint. Opposite-direction
    traffic stays separate; both contributions count, without a symmetrizing
    Python dictionary or float weights. Mutual u/v traffic has unchanged distance
    when u/v swap and is excluded from the swap delta.
    """

    def __init__(self, traffic, cores_per_node=1):
        _positive_integer("cores_per_node", cores_per_node)
        if traffic.size % cores_per_node:
            raise ValueError("traffic size must be divisible by cores_per_node")
        self.traffic = traffic
        self.cores_per_node = cores_per_node
        self._positions = None
        self._offsets = array("Q", [0]) * (traffic.size + 1)
        for (src, dst), _ in traffic.items():
            if src != dst:
                self._offsets[src + 1] += 1
                self._offsets[dst + 1] += 1
        for unit in range(traffic.size):
            self._offsets[unit + 1] += self._offsets[unit]
        entries = self._offsets[-1]
        self._neighbors = array("I", [0]) * entries
        self._weights = array("Q", [0]) * entries
        cursor = self._offsets[:-1]
        for (src, dst), weight in traffic.items():
            if src == dst:
                continue
            for owner, neighbor in ((src, dst), (dst, src)):
                index = cursor[owner]
                self._neighbors[index] = neighbor
                self._weights[index] = weight
                cursor[owner] += 1

    @property
    def buffer_bytes(self):
        return sum(len(values) * values.itemsize
                   for values in (self._offsets, self._neighbors, self._weights))

    @property
    def storage_bytes(self):
        return sum(sys.getsizeof(values)
                   for values in (self._offsets, self._neighbors, self._weights))

    @property
    def positions(self):
        self._require_positions()
        return tuple(self._positions)

    def set_positions(self, positions):
        """Copy integer coordinates; block restrictions are checked by placement.py."""
        if isinstance(positions, Mapping):
            if (any(type(key) is not int for key in positions) or
                    set(positions) != set(range(self.traffic.size))):
                raise ValueError("positions must cover every integer unit ID exactly once")
            coords = [positions[unit] for unit in range(self.traffic.size)]
        else:
            try:
                coords = list(positions)
            except TypeError:
                raise ValueError("positions must be a coordinate sequence or integer-ID mapping") from None
        if len(coords) != self.traffic.size:
            raise ValueError("positions must cover every unit exactly once")
        normalized = []
        for xy in coords:
            if (not isinstance(xy, (tuple, list)) or len(xy) != 2 or
                    any(type(value) is not int or value < 0 for value in xy)):
                raise ValueError("positions need two nonnegative integer coordinates per unit")
            normalized.append(tuple(xy))
        if len(set(normalized)) != len(normalized):
            raise ValueError("positions must use distinct cells")
        self._positions = normalized

    def _require_positions(self):
        if self._positions is None:
            raise ValueError("set_positions must be called before evaluating cost")

    @staticmethod
    def dist(a, b):
        return abs(a[0] - b[0]) + abs(a[1] - b[1])

    def total(self):
        self._require_positions()
        return sum(weight * self.dist(self._positions[src], self._positions[dst])
                   for (src, dst), weight in self.traffic.items())

    def breakdown(self):
        self._require_positions()
        intra = inter = 0
        for (src, dst), weight in self.traffic.items():
            cost = weight * self.dist(self._positions[src], self._positions[dst])
            if src // self.cores_per_node == dst // self.cores_per_node:
                intra += cost
            else:
                inter += cost
        return {"total": intra + inter, "intra_node": intra, "inter_node": inter}

    def swap_delta(self, u, v):
        self._require_positions()
        _endpoint(u, self.traffic.size)
        _endpoint(v, self.traffic.size)
        if u == v:
            return 0
        delta = 0
        for owner, replacement in ((u, v), (v, u)):
            old, new = self._positions[owner], self._positions[replacement]
            for index in range(self._offsets[owner], self._offsets[owner + 1]):
                neighbor = self._neighbors[index]
                if neighbor == u or neighbor == v:
                    continue
                pos = self._positions[neighbor]
                delta += self._weights[index] * (self.dist(new, pos) - self.dist(old, pos))
        return delta

    def swap(self, u, v):
        self._require_positions()
        _endpoint(u, self.traffic.size)
        _endpoint(v, self.traffic.size)
        self._positions[u], self._positions[v] = self._positions[v], self._positions[u]


def main():
    ap = argparse.ArgumentParser(description="Inspect core DAG traffic and exact placement packet-hop cost")
    ap.add_argument("--dag", required=True)
    ap.add_argument("--system_config", required=True)
    ap.add_argument("--section", choices=["decode", "prefill"], default="decode")
    ap.add_argument("--mapping", help="optional placement JSON; default: identity")
    ap.add_argument("--progress_lines", type=int, default=1_000_000)
    args = ap.parse_args()
    started = time.perf_counter()

    def progress(info):
        print(f"[traffic] {info['lines']:,} lines; {info['ops']:,} ops; "
              f"{info['packets']:,} packets; {info['unit_pairs']:,} pairs; "
              f"{info['elapsed_s']:.1f}s", file=sys.stderr, flush=True)

    try:
        cfg = json.loads(Path(args.system_config).read_text(encoding="utf-8"))[args.section]
        node_rows, node_cols = cfg["node_grid"]
        core_rows, core_cols = cfg["core_grid"]
        dimensions = (cfg["num_nodes"], node_rows, node_cols, core_rows, core_cols)
        validate_layout(*dimensions)
        if args.mapping:
            data = json.loads(Path(args.mapping).read_text(encoding="utf-8"),
                              object_pairs_hook=unique_json_object)
            positions = validate_mapping(data, *dimensions)
        else:
            from unit_mapping import unit_to_grid
            total = cfg["num_nodes"] * core_rows * core_cols
            positions = {unit: unit_to_grid(unit, node_cols, core_cols, core_rows)
                         for unit in range(total)}
        traffic = read_dag_traffic(args.dag, cfg["num_nodes"], core_rows * core_cols,
                                   progress=progress, progress_lines=args.progress_lines)
        model = PacketHopCostModel(traffic.units, traffic.cores_per_node)
        model.set_positions(positions)
    except (OSError, ValueError, KeyError, TypeError) as exc:
        ap.exit(1, f"ERROR: {exc}\n")
    result = traffic.summary()
    result.update(packet_hops=model.breakdown(), adjacency_buffer_bytes=model.buffer_bytes,
                  adjacency_storage_bytes=model.storage_bytes,
                  elapsed_s=time.perf_counter() - started)
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()

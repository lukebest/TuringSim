"""Aggregate representative DAG traffic without retaining per-operation data."""
from math import lcm
from pathlib import Path

from mapping_artifacts import load_json
from placement import validate_layout
from traffic import DAGTraffic, PackedTraffic, read_dag_traffic


def load_profiles(profiles, mode, logger=print):
    if mode not in ("packet_weighted", "equal_workload"):
        raise ValueError("traffic_mode must be packet_weighted or equal_workload")
    datasets, details = [], []
    layout = None
    seen = set()
    cfg = None
    for dag, system, section in profiles:
        canonical = Path(dag).resolve()
        if canonical in seen:
            raise ValueError(f"duplicate profile DAG: {dag}")
        seen.add(canonical)
        current = load_json(system)[section]
        dims = (current["num_nodes"], *current["node_grid"], *current["core_grid"])
        validate_layout(*dims)
        if layout is not None and dims != layout:
            raise ValueError("representative profiles must have identical node/core grids")
        layout = dims
        if cfg is None:
            cfg = current
        logger(f"[map_opt] reading traffic: {dag}")
        traffic = read_dag_traffic(
            dag, dims[0], dims[3] * dims[4],
            progress=lambda info: logger(f"[map_opt] traffic progress: {info}"))
        datasets.append(traffic)
        details.append({"dag": str(dag), "system_config": str(system),
                        "section": section, "traffic": traffic.summary()})
    if not datasets:
        raise ValueError("at least one traffic profile is required")
    counts = [d.packet_count for d in datasets if d.packet_count]
    scale = lcm(*counts) if mode == "equal_workload" and counts else 1
    factors = [scale // d.packet_count if mode == "equal_workload" and d.packet_count
               else 1 for d in datasets]
    for detail, factor in zip(details, factors):
        detail["integer_weight_multiplier"] = factor
    if len(datasets) == 1 and factors[0] == 1:
        combined = datasets[0]
    else:
        units = PackedTraffic.from_pairs(datasets[0].units.size,
            ( (pair, count * factor) for d, factor in zip(datasets, factors)
              for pair, count in d.units.items()))
        cpp = datasets[0].cores_per_node
        nodes = PackedTraffic.from_pairs(layout[0],
            (((s // cpp, t // cpp), count) for (s, t), count in units.items()
             if s // cpp != t // cpp))
        combined = DAGTraffic(
            units, nodes, layout[0], cpp,
            sum(d.op_count for d in datasets), sum(d.compute_ops for d in datasets),
            sum(d.barrier_ops for d in datasets), sum(d.dependency_lines for d in datasets),
            all(d.numeric_ids for d in datasets),
            sum(d.intra_node_packets * f for d, f in zip(datasets, factors)),
            sum(d.inter_node_packets * f for d, f in zip(datasets, factors)),
            sum(d.self_packets * f for d, f in zip(datasets, factors)))
    # Equal-workload cost / denominator = mean hops per packet across nonempty profiles.
    denominator = scale * len(counts) if mode == "equal_workload" and counts else 1
    return cfg, combined, details, denominator

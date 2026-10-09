import ast
import csv
import os 
import json 
from pathlib import Path

import logging
from src.node_level.common.logger import init_logger

from src.node_level.common.utils import byte_to_str

from src.core_level.common import Wafer
from src.core_level.layers import LinearLayer, GroupedLinearLayer, MLALayer, MHALayer, UnicastLayer, MulticastLayer, AllreduceLayer
from src.core_level.common.tensor import TensorRegistry
from src.core_level.layers.view import View
from src.core_level.layers.split import Split
from src.core_level.layers.transpose import Transpose
from src.core_level.layers.concat import Concat
from src.core_level.layers.slice import Slice
from src.core_level.layers.reduce import Sum
from src.core_level.layers.add import AddLayer
from src.core_level.layers.alltoallv import AlltoAllv
from src.core_level.layers.barrier import Barrier

from src.core_level.common.graph import init_graph
from src.core_level.common.barrier_schedule import BarrierSchedule, Stage1Barrier
from src.core_level.common.tile import load_tiling_config
from src.core_level.common.trace_writer import TraceOutput


def _raise_unsupported_operation(row, node_id, iteration, csv_fname):
    """Fail during registration, before any layers are mapped or exported."""
    raise NotImplementedError(
        f"Unsupported stage-1 operation {row['operation']!r}: "
        f"uid={row['uid']!r}, node_id={node_id}, iteration={iteration!r}, "
        f"input={csv_fname!r}. No stage-2 implementation is available; "
        "refusing to skip it."
    )


def _export_finished_node(wafer, node_id, iteration, trace_dir,
                          layer_attrs, last_producing_uid, exported):
    """Export and release trace-building state, but keep peer-visible tensors."""
    wafer.export_traces_for_node(node_id, iteration, str(trace_dir))
    layer_attrs.pop(node_id, None)
    last_producing_uid.pop(node_id, None)
    exported.add(node_id)


def generate_traces(args):
    init_logger(level=args.log.upper(), path='logs/generate_traces.log')

    mode = "decode" if args.iter.startswith("decode") else "prefill"
    with open(args.system_config, "r") as f:
        cfg = json.load(f)[mode]
    
        node_grid = cfg["node_grid"]
        core_grid = cfg["core_grid"]

    storage = getattr(args, 'trace_storage', 'stream')
    if storage not in {'stream', 'memory'}:
        raise ValueError("trace_storage must be 'stream' or 'memory'")
    # Direct Stage-2 regeneration must not leave a stale wrapper certificate,
    # even when failure preserves the previous completed trace tree.
    manifest = Path(args.outdir) / '.wrapper_generation_manifest.json'
    for certificate in (manifest, manifest.with_name(manifest.name + '.tmp')):
        try:
            certificate.unlink()
        except FileNotFoundError:
            pass
    with TraceOutput(args.outdir, args.iter, node_grid[0] * node_grid[1],
                     core_grid[0] * core_grid[1], streaming=storage == 'stream') as output:
        wafer = Wafer(node_grid, core_grid, trace_writer=output.writer)
        print("Trace storage: stream; handle/buffer budget: 64 x 64 KiB (4 MiB)"
              if output.writer is not None else "Trace storage: memory (comparison mode)",
              flush=True)
        print(f"Trace staging: {output.staging}", flush=True)
        _generate_traces(args, wafer, output.staging / 'decode')


def _generate_traces(args, wafer, trace_dir):
    if args.layers != "all":
        layers_to_process = args.layers.split(",")
    prec = args.dtype

    graph = init_graph(args.iter, wafer.num_nodes, dir=f"{args.outdir}/graph")
    barrier_schedule = BarrierSchedule(graph.graph, wafer.num_nodes)

    # clear logs
    log_dir = "logs/core_level"
    for fname in os.listdir(log_dir):
        fpath = os.path.join(log_dir, fname)
        if os.path.isfile(fpath):
            os.remove(fpath)
    
    layer_attrs = {}
    for node_id in range(wafer.num_nodes):
        logging.info("Generating traces for node {}...".format(node_id))

        csv_fname = f"{args.outdir}/nodes/decode/node_{node_id}/{args.iter}.csv"

        # Load CSV
        data = []
        with open(csv_fname, mode="r") as csv_file:
            csv_reader = csv.DictReader(csv_file, delimiter=";")  # Automatically uses the first row as headers
            for row in csv_reader:
                data.append(row)

        if args.layers != "all":
            data = [row for row in data
                    if row["uid"].split("_")[0] in layers_to_process]

        layer_attrs[node_id] = {}
        for row in data:
            # Preserve boundary-query metadata exclusion, but never let a
            # queries_* UID hide an unsupported computation or collective.
            if (row["uid"].split("_")[0] == "queries"
                    and row["operation"] in {"View", "Split", "Transpose", "Concat", "Slice"}):
                continue

            if row["operation"] == "Linear":
                uid = row["uid"]

                in_dims = row["Dimensions"].split(" x ")[0][1:-1].split(", ")
                M, K = int(in_dims[0]), int(in_dims[1])
                out_dims = row["Dimensions"].split(" -> ")[-1][1:-1].split(", ")
                assert int(out_dims[0]) == M, "M dimension mismatch."
                M, N = int(out_dims[0]), int(out_dims[1])

                dims = (M, K, N)
                
                tile_size = None 
                
                layer_attrs[node_id][uid] = {
                    "type": LinearLayer, 
                    "attrs":{"uid": uid, "node_id": node_id, "graph": graph, "dims": dims, "tile_size": tile_size, "wafer": wafer, "prec": prec}
                }

            elif row["operation"] == "Barrier":
                # Stats-only rows have no tensor-graph node. The scheduling
                # overlay below restores their original phase boundaries.
                continue

            elif row["operation"] == "Add":
                uid = row["uid"]
                dims = ast.literal_eval(row["Dimensions"])
                layer_attrs[node_id][uid] = {
                    "type": AddLayer,
                    "attrs": {"uid": uid, "node_id": node_id, "dims": dims,
                              "graph": graph, "wafer": wafer, "prec": prec}
                }

            elif row["operation"] == "Sum":
                uid = row["uid"]
                input_dims = list(map(int, row["Dimensions"].split(" -> ")[0][1:-1].split(", ")))
                axis = int(row["Dimensions"].split(" -> ")[1])
                output_dims = list(map(int, row["Dimensions"].split(" -> ")[2][1:-1].split(", ")))

                layer_attrs[node_id][uid] = {
                    "type": Sum, 
                    "attrs":{"uid": uid, "node_id": node_id, "axis": axis, "input_dims": input_dims, "graph": graph, "wafer": wafer, "prec": prec}
                }

            elif row["operation"] == "GroupedLinear":
                uid = row["uid"]

                in_dims = row["Dimensions"].split(" x ")[0][1:-1].split(", ")
                B, M, K = int(in_dims[0]), int(in_dims[1]), int(in_dims[2])
                out_dims = row["Dimensions"].split(" -> ")[-1][1:-1].split(", ")
                assert int(out_dims[0]) == B, "Batch dimension mismatch."
                assert int(out_dims[1]) == M, "M dimension mismatch."
                B, M, N = int(out_dims[0]), int(out_dims[1]), int(out_dims[2])

                tile_size = None 
                
                dims = (B, M, K, N)
                layer_attrs[node_id][uid] = {
                    "type": GroupedLinearLayer, 
                    "attrs":{"uid": uid, "node_id": node_id, "graph": graph, "dims": dims, "tile_size": tile_size, "wafer": wafer, "prec": prec}
                }

            elif row["operation"] == "MLAAbsorbAttention":
                uid = row["uid"]
                out_dims = row["Dimensions"].split(" -> ")[-1][1:-1].split(", ")
                bsz, seqlen_q, num_heads, kv_lora_rank = int(out_dims[0]), int(out_dims[1]), int(out_dims[2]), int(out_dims[3])
                assert seqlen_q == 1, "Only support seqlen_q == 1 for decoding."
                pe_dims = row["Dimensions"].split(" -> ")[0].split(", PE: ")[-1][1:-1].split(", ")
                assert int(pe_dims[0]) == bsz
                _, seqlen_kv, qk_rope_head_dim = int(pe_dims[0]), int(pe_dims[1]), int(pe_dims[2])

                q_dims = bsz, seqlen_q, num_heads, kv_lora_rank
                kv_dims = bsz, seqlen_kv, kv_lora_rank
                pe_dims = bsz, seqlen_kv, qk_rope_head_dim

                q_tile_size = load_tiling_config("configs/tiling.json", "MLAQ", q_dims, uid)
                kv_tile_size = load_tiling_config("configs/tiling.json", "MLAKV", kv_dims, uid)

                layer_attrs[node_id][uid] = {
                    "type": MLALayer, 
                    "attrs":{
                        "uid": uid,
                        "node_id": node_id,
                        "graph": graph,
                        "q_dims": q_dims,
                        "kv_dims": kv_dims,
                        "pe_dims": pe_dims,
                        "q_tile_size": q_tile_size,
                        "kv_tile_size": kv_tile_size,
                        "wafer": wafer,
                        "prec": prec
                    }
                }
            
            elif row["operation"] == "SelfAttention":
                uid = row["uid"]
                out_dims = row["Dimensions"].split(" -> ")[-1][1:-1].split(", ")
                bsz, seqlen_q, num_heads, head_dim = int(out_dims[0]), int(out_dims[1]), int(out_dims[2]), int(out_dims[3])
                assert seqlen_q == 1, "Only support seqlen_q == 1 for decoding."
                kv_dims = row["Dimensions"].split(" -> ")[0].split(", V: ")[-1][1:-1].split(", ")
                
                _, seqlen_kv, num_kv_heads, _ = int(kv_dims[0]), int(kv_dims[1]), int(kv_dims[2]), int(kv_dims[3])
                assert int(kv_dims[0]) == bsz             

                q_dims = bsz, seqlen_q, num_heads, head_dim
                kv_dims = bsz, seqlen_kv, num_kv_heads, head_dim

                q_tile_size = load_tiling_config("configs/tiling.json", "MHAQ", q_dims, uid)
                kv_tile_size = load_tiling_config("configs/tiling.json", "MHAKV", kv_dims, uid)

                layer_attrs[node_id][uid] = {
                    "type": MHALayer, 
                    "attrs":{
                        "uid": uid,
                        "node_id": node_id,
                        "graph": graph,
                        "q_dims": q_dims,
                        "kv_dims": kv_dims,
                        "q_tile_size": q_tile_size,
                        "kv_tile_size": kv_tile_size,
                        "wafer": wafer,
                        "prec": prec
                    }
                }                


            elif row["operation"] == "Multicast":
                uid = row["uid"]
                dims = list(map(int, row["Dimensions"][1:-1].split(","))) 
                comm_group = row["comm. group"][1:-1].split(",")
                dst_nodes = list(map(int, comm_group))

                layer_attrs[node_id][uid] = {
                    "type": MulticastLayer, 
                    "attrs":{"uid": uid, "src": node_id, "dsts": dst_nodes, "graph": graph, "dims": dims, "wafer": wafer, "prec": prec}
                }

            elif row["operation"] == "Unicast":
                uid = row["uid"]
                dims = list(map(int, row["Dimensions"][1:-1].split(", ")))
                dst_node = int(row["comm. group"])

                layer_attrs[node_id][uid] = {
                    "type": UnicastLayer, 
                    "attrs":{"uid": uid, "node_id": node_id, "src": node_id, "dst": dst_node, "graph": graph, "dims": dims, "wafer": wafer, "prec": prec}
                }

            elif row["operation"] == "AllReduce":
                uid = row["uid"]
                dims = list(map(int, row["Dimensions"][1:-1].split(", ")))
                comm_group = list(map(int, row["comm. group"][1:-1].split(",")))

                layer_attrs[node_id][uid] = {
                    "type": AllreduceLayer, 
                    "attrs":{"uid": uid, "node_id": node_id, "comm_group": comm_group, "graph": graph, "dims": dims, "wafer": wafer, "prec": prec}
                }

            elif row["operation"] == "AlltoAll":
                uid = row["uid"]
                comm_group = list(map(int, row["comm. group"][1:-1].split(",")))
                dims = list(map(int, row["Dimensions"].split(" -> ")[0][1:-1].split(", ")))
                input_split = list(map(int, row["Dimensions"].split(" -> ")[1][1:-1].split(", ")))
                
                layer_attrs[node_id][uid] = {
                    "type": AlltoAllv, 
                    "attrs":{"uid": uid, "node_id": node_id, "comm_group": comm_group, "graph": graph, "dims": dims, "input_split": input_split, "wafer": wafer, "prec": prec}
                }

            elif row["operation"] == "AllGather":
                _raise_unsupported_operation(row, node_id, args.iter, csv_fname)

            elif row["operation"] == "View":
                uid = row["uid"]
                input_dims = list(map(int, row["Dimensions"].split(" -> ")[0][1:-1].split(", ")))
                output_dims = list(map(int, row["Dimensions"].split(" -> ")[1][1:-1].split(", ")))

                layer_attrs[node_id][uid] = {
                    "type": View, 
                    "attrs":{"uid": uid, "node_id": node_id, "input_dims": input_dims, "output_dims": output_dims, "graph": graph, "prec": prec}
                }

            elif row["operation"] == "Split":
                uid = row["uid"]
                axis = int(row["Dimensions"].split(" -> ")[0])
                split_dims = list(map(int, row["Dimensions"].split(" -> ")[1][1:-1].split(", ")))
                input_dims = list(map(int, row["Dimensions"].split(" -> ")[2][1:-1].split(", ")))

                layer_attrs[node_id][uid] = {
                    "type": Split, 
                    "attrs":{"uid": uid, "node_id": node_id, "axis": axis, "split_dims": split_dims, "input_dims": input_dims, "graph": graph, "prec": prec}
                }

            elif row["operation"] == "Transpose":
                uid = row["uid"]

                axes = list(map(int, row["Dimensions"].split(" -> ")[0][1:-1].split(", ")))
                input_dims = list(map(int, row["Dimensions"].split(" -> ")[1][1:-1].split(", ")))
                output_dims = list(map(int, row["Dimensions"].split(" -> ")[2][1:-1].split(", ")))

                layer_attrs[node_id][uid] = {
                    "type": Transpose, 
                    "attrs":{"uid": uid, "node_id": node_id, "axes": axes, "input_dims": input_dims, "output_dims": output_dims, "graph": graph, "prec": prec}
                }
            
            elif row["operation"] == "Concat":
                uid = row["uid"]

                axis = int(row["Dimensions"].split(" -> ")[0])
                concat_dims = list(map(int, row["Dimensions"].split(" -> ")[1][1:-1].split(", ")))
                output_dims = list(map(int, row["Dimensions"].split(" -> ")[2][1:-1].split(", ")))

                input_dims = []
                for d in concat_dims:
                    input_dim = list(output_dims)
                    input_dim[axis] = d
                    input_dims.append(input_dim)

                layer_attrs[node_id][uid] = {
                    "type": Concat, 
                    "attrs":{"uid": uid, "node_id": node_id, "axis": axis, "input_dims": input_dims, "graph": graph, "prec": prec}
                }

            elif row["operation"] == "Slice":
                uid = row["uid"]

                input_dims = list(map(int, row["Dimensions"].split(" -> ")[0][1:-1].split(", ")))
                axis = int(row["Dimensions"].split(" -> ")[1])
                rng_start, rng_end = map(int, row["Dimensions"].split(" -> ")[2].split(":"))
                index_rng = (rng_start, rng_end)

                layer_attrs[node_id][uid] = {
                    "type": Slice, 
                    "attrs":{"uid": uid, "node_id": node_id, "axis": axis, "index_rng": index_rng, "input_dims": input_dims, "graph": graph, "prec": prec}
                }

            else:
                _raise_unsupported_operation(row, node_id, args.iter, csv_fname)

        barrier_schedule.add_node_rows(node_id, data, layer_attrs[node_id])

    # Layer categories for cross-layer barrier insertion
    INSTRUCTION_PRODUCING_LAYERS = {
        LinearLayer, GroupedLinearLayer, MLALayer, Sum, AddLayer,
        AllreduceLayer, UnicastLayer, MulticastLayer, AlltoAllv,
    }
    METADATA_LAYERS = {View, Split, Transpose, Concat, Slice}

    # Run layers from the compute graph in topological order
    topo_queue = barrier_schedule.get_topological_order()
    # No instruction objects are stored in this overlay. Release its graph
    # copy now, before mapping large layers; the ordered events suffice.
    del barrier_schedule

    # Per-node tracking for cross-layer barriers
    last_producing_uid = {}  # node_id → uid of last instruction-producing layer
    barrier_counter = 0

    # Finalize each node only after ALL its operations/gates have been mapped.
    # Streaming avoids retaining text while interleaved nodes remain unfinished.
    remaining = {}
    for node in topo_queue:
        if isinstance(node, Stage1Barrier):
            for node_id in node.group:
                remaining[node_id] = remaining.get(node_id, 0) + 1
            continue
        if node.op_type not in ["root"] and node.uid in layer_attrs[node.node_id]:
            remaining[node.node_id] = remaining.get(node.node_id, 0) + 1
    exported = set()

    # C4a.5 OOM fix (round 2): the topo order is layer-synchronized across
    # nodes, so per-node exports fire only in the FINAL layers - during
    # layers 0..60 nothing is released and the process accumulates ~1 MB/op
    # (measured: 63 GB RSS at 58,885 ops = decode23/61, kernel OOM kill on
    # a 62 GB machine). Release tensors mid-run instead: precompute
    # per-tensor consumer counts from the compute graph and drop each
    # tensor as soon as its last consumer has run.
    pending = {}
    for t_uid, edge in graph.edges.items():
        pending[t_uid] = len({(nid, op) for (nid, op) in edge["dsts"]
                              if op in layer_attrs.get(nid, {})})

    # Layer-completion gate: comm layers implicitly fetch peer tensors that
    # are NOT graph-declared inputs (e.g. AllreduceLayer fetches the ring
    # successor's input as next_tensor). All such fetches are same-layer,
    # so a tensor is only dropped once (a) all its graph-declared consumers
    # have run AND (b) every op of its birth layer has completed.
    layer_remaining = {}
    for node in topo_queue:
        if isinstance(node, Stage1Barrier):
            continue  # synchronization does not consume or create tensors
        if node.op_type not in ["root"] and node.uid in layer_attrs[node.node_id]:
            lname = node.uid.split("_")[0]
            layer_remaining[lname] = layer_remaining.get(lname, 0) + 1
    birth_layer = {}   # tensor uid -> layer name it was created in

    def _rss_mb():
        """Current RSS in MB (Linux /proc, Windows psapi, best effort)."""
        try:
            with open("/proc/self/status") as fh:
                for line in fh:
                    if line.startswith("VmRSS:"):
                        return int(line.split()[1]) / 1024.0
        except OSError:
            pass
        try:
            import ctypes
            class PMC(ctypes.Structure):
                _fields_ = [("cb", ctypes.c_uint32), ("PageFaultCount", ctypes.c_uint32),
                            ("PeakWorkingSetSize", ctypes.c_size_t), ("WorkingSetSize", ctypes.c_size_t),
                            ("QuotaPeakPagedPoolUsage", ctypes.c_size_t), ("QuotaPagedPoolUsage", ctypes.c_size_t),
                            ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t), ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
                            ("PagefileUsage", ctypes.c_size_t), ("PeakPagefileUsage", ctypes.c_size_t)]
            pmc = PMC()
            pmc.cb = ctypes.sizeof(pmc)
            k32 = ctypes.windll.kernel32
            k32.GetCurrentProcess.restype = ctypes.c_void_p
            gpmi = ctypes.windll.psapi.GetProcessMemoryInfo
            gpmi.argtypes = [ctypes.c_void_p, ctypes.POINTER(PMC), ctypes.c_uint32]
            if gpmi(k32.GetCurrentProcess(), ctypes.byref(pmc), ctypes.sizeof(pmc)):
                return pmc.WorkingSetSize / (1024.0 * 1024.0)
        except Exception:
            pass
        return -1.0

    processed = 0

    def _finish_node(node_id):
        # Do not drop this node's tensors here.  A node can finish all of its
        # graph-declared operations before another node executes an implicit
        # collective access to one of its tensors.  AllreduceLayer, for
        # example, reads the ring successor's input tensor even though that
        # peer access is not represented in graph.edges.  Dropping by node at
        # this point caused the final LM-head allreduce to re-create tensors
        # that had already been freed (the TensorRegistry CANARY warning).
        #
        # export_traces_for_node() finalizes buffered files (or releases the
        # legacy in-memory traces). Tensor lifetime remains
        # governed by the layer-completion sweep below, where all implicit
        # same-layer collective users are known to have finished.
        _export_finished_node(wafer, node_id, args.iter, trace_dir,
                              layer_attrs, last_producing_uid, exported)
        print(f"Exported traces for node {node_id}.")

    for node in topo_queue:
        if isinstance(node, Stage1Barrier):
            print(f"Mapping Barrier {node.uid} group={node.group} "
                  f"occurrence={node.occurrence}")
            all_cores = [wafer.get_core(node_id, core_id)
                         for node_id in node.group
                         for core_id in range(wafer.num_cores_per_node)]
            for core in all_cores:
                Barrier(node.uid, all_cores).map_to_core(core)
            # Pending gates count as work: never export/release a node's
            # traces before its trailing or otherwise instruction-free gates.
            for node_id in node.group:
                remaining[node_id] -= 1
                if remaining[node_id] == 0:
                    _finish_node(node_id)
            continue

        print(f"Mapping {node.uid} in node_id {node.node_id}")

        if node.op_type in ["root"]:
            continue

        node_id = node.node_id
        uid = node.uid

        if uid not in layer_attrs.get(node_id, {}):
            # (.get: finished nodes have their layer_attrs popped by
            #  _finish_node; their remaining queue entries are always
            #  filtered-out ops and must be skipped, not KeyError'd)
            continue

        layer_class = layer_attrs[node_id][uid]["type"]
        layer_params = layer_attrs[node_id][uid]["attrs"]

        # Insert cross-layer barrier before instruction-producing layers
        if layer_class in INSTRUCTION_PRODUCING_LAYERS:
            if node_id in last_producing_uid:
                barrier_id = f"cross_layer_{barrier_counter}"
                barrier_counter += 1
                all_cores = [wafer.get_core(node_id, i)
                             for i in range(wafer.num_cores_per_node)]
                for core in all_cores:
                    Barrier(barrier_id, all_cores).map_to_core(core)

        # Capture actual registrations, including private/implicit peer tensors,
        # rather than copying the entire live registry before and after every op.
        with TensorRegistry.track_registrations() as registrations:
            layer = layer_class(**layer_params)
            layer.log_stats()

        if layer_class in INSTRUCTION_PRODUCING_LAYERS:
            last_producing_uid[node_id] = uid

        # Release memory (C4a.5 OOM fix): decrement this op's input consumer
        # counts, then drop (a) tensors it created that no later op consumes
        # and (b) input tensors whose consumers are all done - in both cases
        # only once the tensor's birth layer has fully completed (guards
        # implicit same-layer peer fetches, e.g. allreduce ring successors).
        for t_uid in set(node.input_tensors):
            if t_uid in pending:
                pending[t_uid] -= 1

        lname = uid.split("_")[0]
        layer_remaining[lname] -= 1
        if layer_remaining[lname] == 0:
            # Layer complete: sweep all its tensors whose consumers are done.
            # Tensors whose last consumer ran mid-layer were skipped by the
            # per-op check below (the layer was still incomplete then), and
            # per-op weights are never consumed at all - without this sweep
            # they would leak until node completion and re-accumulate across
            # all 61 layers of a full run.
            for t_uid in [u for u in TensorRegistry._registry
                          if birth_layer.get(u) == lname and pending.get(u, 0) <= 0]:
                TensorRegistry.drop(t_uid)
        for t_uid in registrations.take_surviving():
            birth_layer[t_uid] = lname
            if pending.get(t_uid, 0) <= 0 and layer_remaining[lname] == 0:
                TensorRegistry.drop(t_uid)
        for t_uid in set(node.input_tensors):
            if (pending.get(t_uid, 0) <= 0
                    and layer_remaining.get(birth_layer.get(t_uid, ""), 1) == 0):
                TensorRegistry.drop(t_uid)
        layer_attrs[node_id].pop(uid, None)

        processed += 1
        if processed % 1000 == 0:
            total_traces = sum(core.next_id
                               for n in wafer.cores for core in wafer.cores[n].values())
            print(f"[mem] ops={processed} layer={uid.split('_')[0]} "
                  f"rss={_rss_mb():.0f}MB tensors={len(TensorRegistry._registry)} "
                  f"traces={total_traces} exported={len(exported)}")

        remaining[node_id] -= 1
        if remaining[node_id] == 0:
            _finish_node(node_id)

    # Safety net: nodes with no processable ops still get their (empty) core
    # files, exactly as the old export-everything call did.
    for node_id in range(wafer.num_nodes):
        if node_id not in exported:
            _finish_node(node_id)

    # The generator is finished and no peer collective can access a tensor
    # after this point.  Clear any roots or bookkeeping leftovers that were
    # intentionally kept alive because their birth layer was unknown.
    TensorRegistry.reset()

import argparse
if __name__=="__main__":
    argparser = argparse.ArgumentParser()
    argparser.add_argument("--system_config", type=str, default="configs/system.json", help="config file path for system parameters")
    argparser.add_argument("--layers", type=str, default="all", help="layers to generate traces for, e.g., 'all', 'decode0,decode1,decode2'")
    argparser.add_argument("--iter", type=str, default="decode0", help="which iteration to generate traces for. e.g., 'prefill', 'decode0'")
    argparser.add_argument("--dtype", choices=["fp16", "fp8"], default="fp16", help="numeric precision")
    argparser.add_argument("--log", choices=["debug", "info", "error"], default="info", help="logging level")
    argparser.add_argument("--outdir", type=str, default="./output", help="directory for generated files")
    argparser.add_argument("--trace_storage", choices=["stream", "memory"], default="stream",
                           help="stream bounded trace buffers (default), or retain text for small comparisons")
    args = argparser.parse_args()
    generate_traces(args)

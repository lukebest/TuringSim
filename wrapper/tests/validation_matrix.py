"""Deterministic presets for the opt-in serial integration campaign."""
import json


BASE = dict(level="core_level", dtype="fp16", bsz=8, context=32,
            decode_len=4, iteration="decode_first", simplified=1,
            dp=7, tp=4, sp=2, mode="alltoall", bpp=0,
            layers="decode10", mapping=False)


def cases():
    result = []

    def add(name, group="small", requires=(), **changes):
        result.append(dict(id=name, group=group, requires=list(requires),
                           parameters={**BASE, **changes}))

    add("baseline")
    # Stage 2 matches uid.split('_')[0]; LM-head rows therefore select as 'lm'.
    add("dense_adjacent_moe_head", layers="decode0,decode3,decode4,lm")
    for batch in (7, 14, 32, 1):
        add(f"batch_{batch}", bsz=batch)
    for context in (128, 1023, 1024, 1025):
        add(f"context_{context}", context=context)
    for dp, tp, sp in ((7, 8, 1), (7, 2, 4), (7, 1, 8), (1, 8, 7)):
        add(f"parallel_{dp}_{tp}_{sp}", dp=dp, tp=tp, sp=sp)
    add("parallel_14_2_2", dp=14, tp=2, sp=2, bsz=28)
    add("parallel_empty_ranks", dp=14, tp=2, sp=2)
    add("iteration_middle", iteration="decode2", simplified=0)
    add("iteration_last", iteration="decode_last")
    add("fp8", dtype="fp8")
    for bpp in (65536, 4096):
        add(f"bpp_{bpp}", bpp=bpp)
    add("fp8_bpp", "interaction", dtype="fp8", bpp=4096)
    add("uneven_batch_sp", "interaction", bsz=9, dp=1, tp=8, sp=7, context=129)
    add("later_fp8", "interaction", dtype="fp8", iteration="decode2", simplified=0)
    add("multicast", "interaction", mode="multicast")
    add("multicast_scope", "interaction", mode="multicast", layers="decode0,decode3,decode4,lm")
    add("multicast_fp8", "interaction", mode="multicast", dtype="fp8")
    add("multicast_bpp", "interaction", mode="multicast", bpp=4096)
    add("multicast_sp", "interaction", mode="multicast", dp=1, tp=8, sp=7, context=129)
    add("mapping_baseline", "mapping", mapping=True)
    add("mapping_fp8", "mapping", mapping=True, dtype="fp8")
    add("mapping_sp", "mapping", mapping=True, dp=7, tp=2, sp=4, context=128)
    add("node_baseline", "node", level="node_level")
    add("node_fp8", "node", level="node_level", dtype="fp8")
    add("node_bpp", "node", level="node_level", bpp=4096)
    add("node_parallel", "node", level="node_level", dp=1, tp=8, sp=7, context=129)
    add("node_iteration", "node", level="node_level", iteration="decode2", simplified=0)
    add("full_baseline", "full", requires=("baseline", "dense_adjacent_moe_head", "mapping_baseline"),
        layers="all", mapping=True)
    add("full_fp8", "full", requires=("fp8", "mapping_fp8"), layers="all", dtype="fp8", mapping=True)
    add("full_multicast", "full", requires=("multicast", "multicast_scope"),
        layers="all", mode="multicast", mapping=True)
    add("full_parallel_context_last", "full",
        requires=("mapping_sp", "iteration_last"), layers="all", mapping=True,
        dp=7, tp=2, sp=4, context=128, iteration="decode_last")
    return result


def config_text(name, parameters):
    p = parameters
    q = json.dumps
    boolean = lambda value: str(value).lower()
    # All settings are explicit: no dependency on ignored wrapper/examples.
    return f'''[run]
name = {q(name)}
level = {q(p['level'])}
skip_generation = false
skip_mapper = false
skip_mapping = false
[workload]
model_config = "deepseekv3"
dtype = {q(p['dtype'])}
bsz = {p['bsz']}
prefill_len = {p['context']}
decode_len = {p['decode_len']}
only_decode = 1
only_prefill = 0
simplified_decode = {p['simplified']}
iteration = {q(p['iteration'])}
[parallelism]
node_grid = [7, 8]
[parallelism.prefill]
dp_attn = 7
tp_attn = 2
sp = 4
moe_comm = {q(p['mode'])}
[parallelism.decode]
dp_attn = {p['dp']}
tp_attn = {p['tp']}
sp = {p['sp']}
moe_comm = {q(p['mode'])}
[adapter]
bytes_per_packet = {p['bpp']}
mac_rate = 1024
elem_rate = 64
[core_level]
gemm_rate = 1024
elem_rate = 64
trace_layers = {q(p['layers'])}
max_trace_gib = {32.0 if p['layers'] == 'all' else 4.0}
[mapping_opt]
enabled = {boolean(p['mapping'])}
beam = 32
top_k = 4
sa_iters = 120000
compact_factor = 1.20
se_weight = 1.0
seed = 42
core_rounds = 10
core_swaps_per_node = 1000
traffic_mode = "packet_weighted"
[noc]
routing = ["DijkstraRouting"]
arbiters = ["MinimumAverageArbiter"]
num_repeats = 1
'''

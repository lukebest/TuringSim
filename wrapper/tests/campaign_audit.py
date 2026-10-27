"""Independent campaign accounting; never imports the adapter's expansion code.

Numeric edge audits use compact arrays. Legacy named-DAG edge audits use a
temporary SQLite index on disk rather than an unbounded Python name dictionary.
Source reconciliation compares endpoint packet counts, compute-duration counts
and shared gate counts; it is not a numerical LLM or tensor-content oracle.
"""
from collections import Counter, defaultdict
import ast
import csv
import json
import math
from pathlib import Path
import re
import sqlite3
import tempfile

from validate_core_mapping import independent_audit, key_values, one_file, verify_geometry


def dimension_audit(plan):
    """Check parameter propagation independently of the Stage-2 trace oracle.

    The current WG models equal *padded*, ceil(context/SP) KV lengths, not
    ragged sequence shards. Record that padding explicitly rather than silently
    treating this as a test of unpadded physical sequence partitioning.
    """
    model = json.loads(plan['model_path'].read_text())
    p = plan['phases']['decode']
    dp, tp, sp = p['dp_attn'], p['tp_attn'], p['sp']
    context = plan['prefill_len'] + int(plan['iter_file'].removeprefix('decode'))
    local_context = (context + sp - 1) // sp
    heads = (model['num_attention_heads'] + tp - 1) // tp
    rank, rope = model['kv_lora_rank'], model['qk_rope_head_dim']
    item_bytes = {'fp16': 2, 'fp8': 1}[plan['dtype']]
    checked = groups = 0
    for node in range(plan['num_nodes']):
        dp_rank = node // (tp * sp)
        batch = plan['bsz'] // dp + (dp_rank < plan['bsz'] % dp)
        q = [batch, 1, heads, rank]
        expected = [q, [batch, local_context, rank], [batch, local_context, rope], q]
        observed = Counter()
        with (plan['outdir'] / f"nodes/decode/node_{node}/{plan['iter_file']}.csv").open() as stream:
            for row in csv.DictReader(stream, delimiter=';'):
                if row['operation'] == 'MLAAbsorbAttention':
                    dimensions = [ast.literal_eval(x) for x in re.findall(r'\[[^]]*\]', row['Dimensions'])]
                    if dimensions != expected:
                        raise ValueError(f'configured batch/context/TP/SP not reflected in {node}:{row["uid"]}')
                    footprint = batch * local_context * (rank + rope) * item_bytes
                    if int(row['memory_footprint (B)']) != footprint:
                        raise ValueError('attention footprint does not match configured precision/dimensions')
                    checked += 1
                if row['operation'] == 'AllReduce':
                    if '_attn_absorb_ar_sp' in row['uid']:
                        block = node // (tp * sp) * tp * sp
                        expected_group = [block + node % tp + i * tp for i in range(sp)]
                        observed['sp'] += 1
                    elif '_attn_absorb_ar_tp' in row['uid']:
                        base = node // tp * tp
                        expected_group = list(range(base, base + tp))
                        observed['tp'] += 1
                    else:
                        continue
                    if ast.literal_eval(row['comm. group']) != expected_group:
                        raise ValueError(f'configured communication group mismatch: {node}:{row["uid"]}')
                    groups += 1
        for axis, degree in (('sp', sp), ('tp', tp)):
            if observed[axis] != (model['num_hidden_layers'] if degree > 1 else 0):
                raise ValueError(f'attention {axis} collective coverage mismatch on node {node}')
    if checked != plan['num_nodes'] * model['num_hidden_layers']:
        raise ValueError('missing attention layers in Stage-1 outputs')
    return dict(status='PASS', attention_rows=checked, collective_groups=groups,
                context=context, local_kv_length=local_context,
                padded_context=local_context * sp, padding=local_context * sp - context,
                dtype=plan['dtype'])


def trace_accounting(plan):
    traffic, compute, gates = Counter(), Counter(), defaultdict(int)
    instructions = byte_count = files = 0
    bpp, cores = plan['bpp'], 36
    for node in range(plan['num_nodes']):
        for local in range(cores):
            core = node * cores + local
            path = plan['outdir'] / f"traces/decode/node_{node}/{plan['iter_file']}/core_{local}.csv"
            byte_count += path.stat().st_size
            files += 1
            occurrences = Counter()
            with path.open() as stream:
                for line in stream:
                    body = line.partition(';')[0].partition('[')[0].split()
                    if not body:
                        continue
                    instructions += 1
                    opcode, values = body[1], body[2:]
                    if opcode == 'BARRIER':
                        digest, = values
                        occurrences[digest] += 1
                        gates[digest] = max(gates[digest], occurrences[digest])
                    elif opcode in {'GEMM', 'ADD'}:
                        work = math.prod(map(int, values))
                        rate = plan['core_gemm_rate' if opcode == 'GEMM' else 'core_elem_rate']
                        compute[max(1, math.ceil(work / rate))] += 1
                    elif opcode in {'READ', 'WRITE', 'COPY', 'MULTICAST'}:
                        args = list(map(int, values))
                        size = args[-1]
                        if size < 0:
                            raise ValueError('negative trace payload')
                        if opcode == 'READ':
                            source, destinations = args[0], [core]
                        elif opcode == 'WRITE':
                            source, destinations = core, [args[0]]
                        else:
                            source, destinations = args[0], args[1:-1]
                        packets = (1 if bpp == 0 else (size + bpp - 1) // bpp) if size else 0
                        for destination in destinations:
                            if source != destination and packets:
                                traffic[source, destination] += packets
                    else:
                        raise ValueError(f'unknown opcode {opcode}')
        if (node + 1) % 8 == 0:
            print(f'[source-audit] {node + 1}/{plan["num_nodes"]} nodes', flush=True)
    return dict(traffic=traffic, compute=compute, barriers=sum(gates.values()),
                instructions=instructions, trace_bytes=byte_count, trace_files=files,
                packets=sum(traffic.values()), computes=sum(compute.values()))


def reconcile_source(plan, expected):
    traffic, compute = Counter(), Counter()
    barriers = 0
    with plan['dag_path'].open() as stream:
        for line in stream:
            fields = line.split()
            if not fields or fields[0] != 'OP':
                continue
            if fields[2] == 'COMM':
                traffic[int(fields[3]), int(fields[4])] += 1
            elif fields[2] == 'COMPUTE':
                compute[int(fields[3])] += 1
            elif fields[2] == 'BARRIER':
                barriers += 1
            else:
                raise ValueError('unknown DAG operation')
    if traffic != expected['traffic']:
        raise ValueError('source -> DAG endpoint packet counts differ')
    if compute != expected['compute'] or barriers != expected['barriers']:
        raise ValueError('source -> DAG computation or gate counts differ')
    return {key: value for key, value in expected.items() if key not in {'traffic', 'compute'}} | {
        'status': 'PASS', 'directed_pairs': len(traffic), 'compute_duration_classes': len(compute)}


def named_edge_audit(dag, timing, graph, stats, scratch):
    """Independent legacy DEP audit, including roots and forward references."""
    positions = {}
    for line in graph.read_text().splitlines():
        fields = line.split()
        if fields and fields[0] == 'NodeLine':
            positions[int(fields[1])] = tuple(map(int, fields[2:4]))
    counts = dict(ops=0, comm=0, compute=0, barrier=0, edges=0, packet_hops=0)
    maximum = -1
    with tempfile.TemporaryDirectory(prefix='.named_audit_', dir=scratch) as folder:
        with sqlite3.connect(str(Path(folder) / 'timings.sqlite')) as db:
            db.execute('PRAGMA journal_mode=OFF')
            db.execute('PRAGMA synchronous=OFF')
            db.execute('PRAGMA cache_size=-32768')
            db.execute('CREATE TABLE ops (uid TEXT PRIMARY KEY, fire INTEGER, end INTEGER, '
                       'has_pred INTEGER DEFAULT 0) WITHOUT ROWID')
            with dag.open() as instructions, timing.open() as rows:
                if rows.readline().split() != ['uid', 'type', 'src', 'dst', 'fireCycle', 'endCycle']:
                    raise ValueError('invalid timing header')
                for line in instructions:
                    fields = line.split()
                    if not fields or fields[0].startswith('#') or fields[0] == 'DEP':
                        continue
                    if fields[0] != 'OP':
                        raise ValueError('unexpected named DAG record')
                    row = rows.readline().split()
                    if len(row) != 6 or row[:2] != fields[1:3]:
                        raise ValueError('DAG/timing identity mismatch')
                    src, dst, fire, end = map(int, row[2:])
                    if fire < 0 or end < fire:
                        raise ValueError('invalid timestamps')
                    kind = fields[2]
                    if kind == 'COMM':
                        if [src, dst] != list(map(int, fields[3:])):
                            raise ValueError('communication endpoints changed')
                        hops = sum(abs(a - b) for a, b in zip(positions[src], positions[dst]))
                        if end - fire < hops + 1:
                            raise ValueError('physical hop lower bound violated')
                        counts['packet_hops'] += hops
                    elif kind == 'COMPUTE':
                        if src != -1 or dst != -1 or end - fire != int(fields[3]):
                            raise ValueError('compute duration changed')
                    elif kind == 'BARRIER':
                        if src != -1 or dst != -1 or end != fire:
                            raise ValueError('invalid barrier timing')
                    else:
                        raise ValueError('unknown DAG operation')
                    counts[kind.lower() if kind != 'COMM' else 'comm'] += 1
                    counts['ops'] += 1
                    maximum = max(maximum, end)
                    db.execute('INSERT INTO ops(uid,fire,end) VALUES (?,?,?)', (fields[1], fire, end))
                if any(line.strip() for line in rows):
                    raise ValueError('extra timing rows')
            with dag.open() as stream:
                for line in stream:
                    fields = line.split()
                    if not fields or fields[0] != 'DEP':
                        continue
                    if len(fields) < 3:
                        raise ValueError('dependency without predecessor')
                    row = db.execute('SELECT fire FROM ops WHERE uid=?', (fields[1],)).fetchone()
                    if row is None:
                        raise ValueError('missing dependency consumer')
                    fire, = row
                    db.execute('UPDATE ops SET has_pred=1 WHERE uid=?', (fields[1],))
                    for pred in fields[2:]:
                        prior = db.execute('SELECT end FROM ops WHERE uid=?', (pred,)).fetchone()
                        if prior is None or prior[0] > fire:
                            raise ValueError(f'dependency violated: {pred} -> {fields[1]}')
                        counts['edges'] += 1
            if db.execute('SELECT count(*) FROM ops WHERE has_pred=0 AND fire<>0').fetchone()[0]:
                raise ValueError('root did not fire at zero')
            counts['roots'] = db.execute('SELECT count(*) FROM ops WHERE has_pred=0').fetchone()[0]
    counts['makespan'] = maximum + 1
    if (counts['makespan'] != int(stats['totalCycles']) or
            counts['comm'] != int(stats['totalPackets']) or
            counts['comm'] != int(stats['deliveredPackets'])):
        raise ValueError('statistics mismatch')
    return counts | {'status': 'PASS'}


def run_audits(plan, evidence, expected=None):
    dimensions = dimension_audit(plan)
    (evidence / 'dimension_audit.json').write_text(json.dumps(dimensions, indent=2) + '\n')
    stats = key_values(one_file(plan['results_dir'], 'statistics_*'))
    timing = one_file(plan['results_dir'], 'trace_timing_*')
    if plan['level'] == 'core_level':
        verify_geometry(plan)
    if plan['level'] == 'core_level' and plan['bpp'] == 0:
        edge = independent_audit(plan['dag_path'], timing, plan['graph_path'], stats)
    else:
        edge = named_edge_audit(plan['dag_path'], timing, plan['graph_path'], stats, evidence)
    if plan['mapping_enabled'] and plan['level'] == 'core_level':
        search = json.loads(plan['mapping_path'].read_text())['search']
        if edge['packet_hops'] != search['cost_final'] or search['cost_final'] > min(
                search['cost_identity'], search['cost_node_only']):
            raise ValueError('placement cost mismatch or regression')
    (evidence / 'edge_audit.json').write_text(json.dumps(edge, indent=2) + '\n')
    if plan['level'] == 'core_level':
        source = reconcile_source(plan, expected if expected is not None else trace_accounting(plan))
        (evidence / 'source_audit.json').write_text(json.dumps(source, indent=2) + '\n')
        from audit_stage2_coverage import audit
        coverage = audit(plan['level_dir'])
        (evidence / 'coverage_audit.json').write_text(json.dumps(coverage, indent=2) + '\n')
        if coverage['status'] != 'PASS':
            raise ValueError(f"Stage-1 -> Stage-2 coverage: {len(coverage['issues'])} issues")
    else:
        source = node_source_accounting(plan)
        (evidence / 'node_source_audit.json').write_text(json.dumps(source, indent=2) + '\n')
    return stats


def node_source_accounting(plan):
    """Independent per-collective byte and packet check, including uneven rings.

    Bytes are absent from COMM records: reconcile the adapter's transfer ledger
    against source dimensions, then reconcile that ledger with actual DAG ops.
    Node-level packetization intentionally aggregates ring rounds into one flow.
    """
    from audit_stage2_coverage import expected_work, COMM
    expected = {}
    allreduce_rows = 0
    item_bytes = {'fp16': 2, 'fp8': 1}[plan['dtype']]
    for node in range(plan['num_nodes']):
        path = plan['outdir'] / f"nodes/{plan['iter_phase']}/node_{node}/{plan['iter_file']}.csv"
        with path.open() as stream:
            for row in csv.DictReader(stream, delimiter=';'):
                if row['operation'] not in COMM:
                    continue
                _, peers = expected_work(row, node, item_bytes)
                if row['operation'] == 'AllReduce':
                    allreduce_rows += 1
                    size = math.prod(ast.literal_eval(row['Dimensions'])) * item_bytes
                    if size != int(row['network_data (B)']):
                        raise ValueError('AllReduce source bytes disagree with precision/dimensions')
                for dst, size in peers.items():
                    if not size:
                        continue
                    key = (node, row['uid'], dst)
                    if key in expected:
                        raise ValueError('duplicate node collective flow')
                    packets = 1 if plan['bpp'] == 0 else (size + plan['bpp'] - 1) // plan['bpp']
                    expected[key] = (size, packets)
    actual = {}
    ledger = Path(str(plan['dag_path']) + '.transfers.jsonl')
    with ledger.open() as stream:
        for line in stream:
            row = json.loads(line)
            key = row['src'], row['uid'], row['dst']
            if key in actual:
                raise ValueError('duplicate adapter transfer ledger entry')
            actual[key] = (row['bytes'], row['packets'])
    if actual != expected:
        raise ValueError('node adapter transfer bytes/packets disagree with source collective dimensions')
    packet_counts = Counter()
    with plan['dag_path'].open() as stream:
        for line in stream:
            fields = line.split()
            if len(fields) < 3 or fields[0] != 'OP' or fields[2] != 'COMM':
                continue
            match = re.fullmatch(r'(.+)@n(\d+)_d(\d+)(?:#(\d+))?', fields[1])
            if match is None:
                raise ValueError('unrecognized node packet operation label')
            uid, src, dst, index = match.groups()
            key = int(src), uid, int(dst)
            if key not in expected or list(map(int, fields[3:])) != [int(src), int(dst)]:
                raise ValueError('node packet endpoints do not match source flow')
            count = expected[key][1]
            if (index is None) != (count == 1) or (index is not None and not 0 <= int(index) < count):
                raise ValueError('node packet ordinal out of range')
            packet_counts[key] += 1
    if packet_counts != Counter({key: value[1] for key, value in expected.items()}):
        raise ValueError('node DAG packet counts disagree with source flows')
    return dict(status='PASS', collective_flows=len(expected), allreduce_rows=allreduce_rows,
                expected_remote_bytes=sum(value[0] for value in expected.values()),
                packets=sum(packet_counts.values()),
                scope='exact aggregate ring bytes; node timing/packetization remain coarse')

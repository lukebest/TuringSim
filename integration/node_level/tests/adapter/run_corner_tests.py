"""Corner-case battery for node_schedule.py: tiny synthetic CSV fixtures.

Each case builds a nodes/graph CSV tree in a temp dir, runs the adapter as a
subprocess, and checks the emitted DAG (or the expected failure message).
Run from anywhere:  python tests/adapter/run_corner_tests.py
"""
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ADAPTER = os.path.join(HERE, "..", "..", "node_schedule.py")
TMP = tempfile.mkdtemp(prefix="corner_")

NODES_HDR = "uid;operation;memory_footprint (B);num_ops (MAC);hbm_reads (B);network_data (B);comm. group;Dimensions"
GRAPH_HDR = "uid;Op Type;Inputs;Outputs;Attributes"

fails = []


def check(cond, msg):
    print(f"  [{'ok ' if cond else 'FAIL'}] {msg}")
    if not cond:
        fails.append(msg)


def N(uid, op, macs=0, net=0, group="N/A", dims="[1]"):
    return f"{uid};{op};0;{macs};0;{net};{group};{dims}"


def G(uid, op, inputs, outputs):
    return f"{uid};{op};{inputs!r};{outputs!r}".replace('"', "'")


def write_case(case, nodes_rows, graph_rows):
    for n in nodes_rows:
        d = os.path.join(TMP, case, "nodes", f"node_{n}")
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, f"{case}.csv"), "w") as fh:
            fh.write(NODES_HDR + "\n" + "\n".join(nodes_rows[n]) + "\n")
    for n in graph_rows:
        d = os.path.join(TMP, case, "graph", f"node_{n}")
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, f"{case}.csv"), "w") as fh:
            fh.write(GRAPH_HDR + "\n" + "\n".join(graph_rows[n]) + "\n")


def run(case, *extra):
    out = os.path.join(TMP, case, "out.dag")
    cmd = [sys.executable, ADAPTER,
           "--nodes_dir", os.path.join(TMP, case, "nodes"),
           "--graph_dir", os.path.join(TMP, case, "graph"),
           "--iter", case, "--out", out, *extra]
    r = subprocess.run(cmd, capture_output=True, text=True)
    text = None
    if r.returncode == 0:
        with open(out) as fh:
            text = fh.read()
    return r.returncode, text, r.stderr


def parse(text):
    ops, deps = {}, {}
    for line in text.splitlines():
        f = line.split()
        if not f or f[0].startswith("#"):
            continue
        if f[0] == "OP":
            ops[f[1]] = f[2:]
        elif f[0] == "DEP":
            deps[f[1]] = set(f[2:])
    return ops, deps


def expect_ok(case, *extra):
    rc, text, err = run(case, *extra)
    check(rc == 0, f"{case}: adapter runs clean (rc={rc}; {err.strip().splitlines()[-1] if err else ''})")
    return parse(text) if rc == 0 else ({}, {})


def expect_fail(case, needle, *extra):
    rc, text, err = run(case, *extra)
    check(rc != 0 and needle in err, f"{case}: fails loudly with {needle!r} (rc={rc})")


# 1. NOOP chain contraction: B must bypass Slice/View and depend on A directly
print("noop_chain")
write_case("noop_chain",
           {0: [N("A", "Linear", macs=8), N("s1", "Slice"), N("s2", "View"), N("B", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:ta"]), G("s1", "Slice", ["0:ta"], ["0:tb"]),
                G("s2", "View", ["0:tb"], ["0:tc"]), G("B", "Linear", ["0:tc"], ["0:td"])]})
ops, deps = expect_ok("noop_chain")
check(set(ops) == {"A@n0", "B@n0"}, f"NOOPs dropped: ops={sorted(ops)}")
check(deps.get("B@n0") == {"A@n0"}, f"B bypasses chain, deps={sorted(deps.get('B@n0', ())) }")
check("A@n0" not in deps, "A is a root (no DEP line)")

# 2. Concat with multiple kept preds: consumer waits on all of them
print("concat_union")
write_case("concat_union",
           {0: [N("A", "Linear", macs=8), N("B", "Linear", macs=8), N("cc", "Concat"), N("C", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:ta"]), G("B", "Linear", [], ["0:tb"]),
                G("cc", "Concat", ["0:ta", "0:tb"], ["0:tc"]), G("C", "Linear", ["0:tc"], ["0:td"])]})
ops, deps = expect_ok("concat_union")
check(deps.get("C@n0") == {"A@n0", "B@n0"}, f"C waits on both Concat inputs, deps={sorted(deps.get('C@n0', ()))}")

# 3. consecutive barriers stay ordered; post-barrier op waits on the latest gate
print("consec_barriers")
write_case("consec_barriers",
           {0: [N("A", "Linear", macs=8), N("bar1", "Barrier"), N("bar2", "Barrier"), N("B", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:ta"]), G("B", "Linear", [], ["0:tb"])]})
ops, deps = expect_ok("consec_barriers")
check(deps.get("bar1") == {"A@n0"}, f"bar1 preds={sorted(deps.get('bar1', ()))}")
check(deps.get("bar2") == {"bar1", "A@n0"}, f"bar2 ordered after bar1, preds={sorted(deps.get('bar2', ()))}")
check(deps.get("B@n0") == {"bar2"}, f"B waits on latest gate, deps={sorted(deps.get('B@n0', ()))}")

# 4. zero-transfer a2a row (self-share only) emits no ops and does not wipe last_kept
print("zero_a2a_lastkept")
z_dims = "[4, 8] -> [4, 0] -> [4, 0]"
write_case("zero_a2a_lastkept",
           {0: [N("A", "Linear", macs=8), N("Z", "AlltoAll", net=100, group=[0, 1], dims=z_dims),
                N("C", "Linear", macs=8), N("bar", "Barrier")],
            1: [N("D", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:full"]),
                G("Z", "AllToAllv", ["0:full", "0:decode10_moe_empty_tensor_1"],
                  ["0:zself", "1:decode10_moe_empty_tensor_2"]),
                G("C", "Linear", ["0:zself"], ["0:tc"])],
            1: [G("D", "Linear", [], ["1:x"])]})
ops, deps = expect_ok("zero_a2a_lastkept")
check(not any(u.startswith("Z@") for u in ops), "self-only a2a emits no COMM ops")
check(deps.get("C@n0") == {"A@n0"}, f"C resolves through zero-a2a to local input, deps={sorted(deps.get('C@n0', ()))}")
check(deps.get("bar") == {"C@n0"}, f"barrier still gated by last kept op, preds={sorted(deps.get('bar', ()))}")

# 5. AllReduce over a 1-node group is local: no transfer, consumers wait on local inputs
print("allreduce_group1")
write_case("allreduce_group1",
           {0: [N("A", "Linear", macs=8), N("ar", "AllReduce", net=150, group=[0]), N("B", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:ta"]), G("ar", "Allreduce", ["0:ta"], ["0:ar_out"]),
                G("B", "Linear", ["0:ar_out"], ["0:tb"])]})
ops, deps = expect_ok("allreduce_group1")
check(not any(v[0] == "COMM" for v in ops.values()), "group-of-1 allreduce emits no COMM ops")
check(deps.get("B@n0") == {"A@n0"}, f"B waits on local contribution only, deps={sorted(deps.get('B@n0', ()))}")

# 6. a2a with all-zero splits: clean assert, not ZeroDivisionError
print("a2a_zero_total")
write_case("a2a_zero_total",
           {0: [N("Z", "AlltoAll", net=100, group=[0, 1], dims="[4, 8] -> [0, 0] -> [0, 0]")]},
           {0: [G("Z", "AllToAllv", ["0:decode10_moe_empty_tensor_1", "0:decode10_moe_empty_tensor_2"],
                  ["0:e0", "1:e1"])]})
expect_fail("a2a_zero_total", "splits sum to zero")

# 7. dependency cycle is caught by the Kahn check
print("cycle")
write_case("cycle",
           {0: [N("A", "Linear", macs=8), N("B", "Linear", macs=8)]},
           {0: [G("A", "Linear", ["0:tb"], ["0:ta"]), G("B", "Linear", ["0:ta"], ["0:tb"])]})
expect_fail("cycle", "cycle")

# 8. unknown op type is rejected
print("unknown_op")
write_case("unknown_op",
           {0: [N("F", "Frobnicate")]},
           {0: [G("F", "Frobnicate", [], ["0:t"])]})
expect_fail("unknown_op", "unknown op type")

# 9. non-exempt unmatched tensor input is rejected
print("unmatched_input")
write_case("unmatched_input",
           {0: [N("A", "Linear", macs=8)]},
           {0: [G("A", "Linear", ["0:missing"], ["0:ta"])]})
expect_fail("unmatched_input", "unmatched non-exempt")

# 10. tensor produced by two rows is rejected
print("dup_tensor")
write_case("dup_tensor",
           {0: [N("A", "Linear", macs=8), N("B", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:t"]), G("B", "Linear", [], ["0:t"])]})
expect_fail("dup_tensor", "produced twice")

# 11. cross-node consumption of a COMPUTE output (no collective) is rejected
print("xnode_comp_dep")
write_case("xnode_comp_dep",
           {0: [N("A", "Linear", macs=8)], 1: [N("B", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:ta"])], 1: [G("B", "Linear", ["0:ta"], ["1:tb"])]})
expect_fail("xnode_comp_dep", "consumed cross-node")

# 12. packetization math: k = ceil(bytes/bpp), consumer waits on all k packets
print("bpp_math")
write_case("bpp_math",
           {0: [N("src", "Linear", macs=8), N("mc", "Multicast", net=10, group=[1], dims="[10]")],
            1: [N("C", "Linear", macs=8)]},
           {0: [G("src", "Linear", [], ["0:t"]), G("mc", "Multicast", ["0:t"], ["1:m"])],
            1: [G("C", "Linear", ["1:m"], ["1:tc"])]})
for bpp, k in ((0, 1), (10, 1), (6, 2), (4, 3)):
    ops, deps = expect_ok("bpp_math", "--bytes_per_packet", str(bpp))
    want = {"mc@n0_d1"} if k == 1 else {f"mc@n0_d1#{i}" for i in range(k)}
    check(want <= set(ops), f"bpp={bpp}: packets {sorted(want)} present")
    check(deps.get("C@n1") == want, f"bpp={bpp}: consumer waits on all {k} packets")

# 13. barrier as a node's first row: empty gate, post-barrier op still waits on it
print("barrier_first_row")
write_case("barrier_first_row",
           {0: [N("bar", "Barrier"), N("A", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:ta"])]})
ops, deps = expect_ok("barrier_first_row")
check("bar" in ops and "bar" not in deps, "gate with no preds is a root")
check(deps.get("A@n0") == {"bar"}, f"A waits on gate, deps={sorted(deps.get('A@n0', ()))}")

# 14. NOOP carrying data is rejected
print("noop_with_data")
write_case("noop_with_data",
           {0: [N("s", "Slice", net=5)]},
           {0: [G("s", "Slice", [], ["0:x"])]})
expect_fail("noop_with_data", "carries data")

# 15. multicast to an empty group moves no data and is dropped
print("mc_empty_group")
write_case("mc_empty_group",
           {0: [N("src", "Linear", macs=8), N("mc", "Multicast", net=10, group=[], dims="[10]")]},
           {0: [G("src", "Linear", [], ["0:t"]), G("mc", "Multicast", ["0:t"], [])]})
ops, deps = expect_ok("mc_empty_group")
check(set(ops) == {"src@n0"}, f"empty-group multicast dropped, ops={sorted(ops)}")

# 16. compute cycle formulas respond to --mac_rate / --elem_rate
print("cycle_rates")
write_case("cycle_rates",
           {0: [N("A", "Linear", macs=100), N("B", "Linear", macs=200), N("S", "Sum", dims="[2, 3, 4]")]},
           {0: [G("A", "Linear", [], ["0:a"]), G("B", "Linear", [], ["0:b"]),
                G("S", "Sum", ["0:a", "0:b"], ["0:s"])]})
ops, _ = expect_ok("cycle_rates")
check(ops["A@n0"] == ["COMPUTE", "1"] and ops["S@n0"] == ["COMPUTE", "1"],
      f"default rates floor at 1 cycle: A={ops['A@n0']}, S={ops['S@n0']}")
ops, _ = expect_ok("cycle_rates", "--mac_rate", "30", "--elem_rate", "5")
check(ops["A@n0"] == ["COMPUTE", "4"] and ops["B@n0"] == ["COMPUTE", "7"] and ops["S@n0"] == ["COMPUTE", "5"],
      f"custom rates: A={ops['A@n0']} (ceil 100/30), B={ops['B@n0']} (ceil 200/30), S={ops['S@n0']} (ceil 24/5)")

# 17. consuming a zero-split (empty) collective output is inconsistent data: fail loudly
print("consumed_empty_output")
write_case("consumed_empty_output",
           {0: [N("A", "Linear", macs=8), N("Z", "AlltoAll", net=100, group=[0, 1], dims=z_dims)],
            1: [N("C", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:full"]),
                G("Z", "AllToAllv", ["0:full", "0:decode10_moe_empty_tensor_1"],
                  ["0:zself", "1:decode10_moe_empty_tensor_2"])],
            1: [G("C", "Linear", ["1:decode10_moe_empty_tensor_2"], ["1:tc"])]})
expect_fail("consumed_empty_output", "no transfer from collective")

# 18. collective output consumed through a NOOP chain still waits on the transfer
print("mc_noop_consumer")
write_case("mc_noop_consumer",
           {0: [N("src", "Linear", macs=8), N("mc", "Multicast", net=10, group=[1], dims="[10]")],
            1: [N("s", "Slice"), N("C", "Linear", macs=8)]},
           {0: [G("src", "Linear", [], ["0:t"]), G("mc", "Multicast", ["0:t"], ["1:m"])],
            1: [G("s", "Slice", ["1:m"], ["1:ms"]), G("C", "Linear", ["1:ms"], ["1:tc"])]})
ops, deps = expect_ok("mc_noop_consumer")
check(set(ops) == {"src@n0", "mc@n0_d1", "C@n1"}, f"ops={sorted(ops)}")
check(deps.get("C@n1") == {"mc@n0_d1"}, f"C waits on transfer through Slice, deps={sorted(deps.get('C@n1', ()))}")

# 19+20. AllReduce ring: wiring follows group order (sorted and unsorted), local
# consumer waits on prev's ring transfer + local contribution
for case, g in (("allreduce_ring3", [0, 1, 2]), ("allreduce_group_order", [2, 0, 1])):
    print(case)
    write_case(case,
               {n: [N(f"A{n}", "Linear", macs=8), N("ar", "AllReduce", net=150, group=g),
                    N(f"B{n}", "Linear", macs=8)] for n in (0, 1, 2)},
               {n: [G(f"A{n}", "Linear", [], [f"{n}:ta"]), G("ar", "Allreduce", [f"{n}:ta"], [f"{n}:ar_out"]),
                    G(f"B{n}", "Linear", [f"{n}:ar_out"], [f"{n}:tb"])] for n in (0, 1, 2)})
    ops, deps = expect_ok(case)
    for n in (0, 1, 2):
        nxt, prev = g[(g.index(n) + 1) % 3], g[g.index(n) - 1]
        check(f"ar@n{n}_d{nxt}" in ops, f"ring transfer {n}->{nxt} present")
        check(deps.get(f"ar@n{n}_d{nxt}") == {f"A{n}@n{n}"},
              f"transfer {n}->{nxt} waits on local contribution, deps={sorted(deps.get(f'ar@n{n}_d{nxt}', ()))}")
        check(deps.get(f"B{n}@n{n}") == {f"ar@n{prev}_d{n}", f"A{n}@n{n}"},
              f"B{n} waits on ring transfer from {prev} + local input, deps={sorted(deps.get(f'B{n}@n{n}', ()))}")

# 21. a2a packetization is per-pair proportional to the splits
print("a2a_bpp_proportional")
write_case("a2a_bpp_proportional",
           {0: [N("src", "Linear", macs=8), N("Z", "AlltoAll", net=9, group=[0, 1, 2],
                                              dims="[3, 3] -> [3, 2, 1] -> [3, 2, 1]")],
            1: [N("C", "Linear", macs=8)],
            2: [N("D", "Linear", macs=8)]},
           {0: [G("src", "Linear", [], ["0:f0", "0:f1", "0:f2"]),
                G("Z", "AllToAllv", ["0:f0", "0:f1", "0:f2"], ["0:zself", "1:z1", "2:z2"])],
            1: [G("C", "Linear", ["1:z1"], ["1:tc"])],
            2: [G("D", "Linear", ["2:z2"], ["2:td"])]})
ops, deps = expect_ok("a2a_bpp_proportional", "--bytes_per_packet", "2")
# bytes: self 9*3//6=4 (excluded), ->1: 9*2//6=3 (k=2), ->2: 9*1//6=1 (k=1)
check({"Z@n0_d1#0", "Z@n0_d1#1", "Z@n0_d2"} <= set(ops), f"per-pair packets present: {sorted(u for u in ops if u.startswith('Z@'))}")
check(deps.get("C@n1") == {"Z@n0_d1#0", "Z@n0_d1#1"}, f"C waits on both packets, deps={sorted(deps.get('C@n1', ()))}")
check(deps.get("D@n2") == {"Z@n0_d2"}, f"D waits on single packet, deps={sorted(deps.get('D@n2', ()))}")

# 22. AllGather: source is inside the group; fan-out to every OTHER member,
# self copy stays local (spelling drift AllGather/Allgather covered by alias)
print("allgather_basic")
write_case("allgather_basic",
           {0: [N("A", "Linear", macs=8), N("ag", "AllGather", net=90, group=[0, 1, 2]),
                N("B", "Linear", macs=8)],
            1: [N("C", "Linear", macs=8)],
            2: [N("D", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:shard0"]),
                G("ag", "Allgather", ["0:shard0"], ["0:ag0_self", "1:ag0_from0", "2:ag0_from0"]),
                G("B", "Linear", ["0:ag0_self"], ["0:tb"])],
            1: [G("C", "Linear", ["1:ag0_from0"], ["1:tc"])],
            2: [G("D", "Linear", ["2:ag0_from0"], ["2:td"])]})
ops, deps = expect_ok("allgather_basic")
check({"ag@n0_d1", "ag@n0_d2"} <= set(ops), f"fan-out transfers present: {sorted(u for u in ops if u.startswith('ag@'))}")
check("ag@n0_d0" not in ops, "no self transfer emitted")
check(deps.get("ag@n0_d1") == {"A@n0"}, f"transfer waits on local shard, deps={sorted(deps.get('ag@n0_d1', ()))}")
check(deps.get("C@n1") == {"ag@n0_d1"}, f"C waits on the transfer, deps={sorted(deps.get('C@n1', ()))}")
check(deps.get("D@n2") == {"ag@n0_d2"}, f"D waits on the transfer, deps={sorted(deps.get('D@n2', ()))}")
check(deps.get("B@n0") == {"A@n0"}, f"B resolves through self copy to local input, deps={sorted(deps.get('B@n0', ()))}")

# 23. AllGather packetization: each fan-out transfer splits independently
print("allgather_bpp")
write_case("allgather_bpp",
           {0: [N("A", "Linear", macs=8), N("ag", "AllGather", net=91, group=[0, 1])],
            1: [N("C", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:shard0"]),
                G("ag", "AllGather", ["0:shard0"], ["0:ag0_self", "1:ag0_from0"])],
            1: [G("C", "Linear", ["1:ag0_from0"], ["1:tc"])]})
ops, deps = expect_ok("allgather_bpp", "--bytes_per_packet", "32")
check({"ag@n0_d1#0", "ag@n0_d1#1", "ag@n0_d1#2"} <= set(ops), f"k=3 packets present: {sorted(u for u in ops if u.startswith('ag@'))}")
check(deps.get("C@n1") == {"ag@n0_d1#0", "ag@n0_d1#1", "ag@n0_d1#2"},
      f"C waits on all 3 packets, deps={sorted(deps.get('C@n1', ()))}")

# 24. zero-byte AllGather emits nothing; consumer resolves through it
print("allgather_zero")
write_case("allgather_zero",
           {0: [N("A", "Linear", macs=8), N("ag", "AllGather", net=0, group=[0, 1]),
                N("B", "Linear", macs=8)],
            1: [N("C", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:shard0"]),
                G("ag", "AllGather", ["0:shard0"], ["0:ag0_self"]),
                G("B", "Linear", ["0:ag0_self"], ["0:tb"])],
            1: [G("C", "Linear", ["1:decode10_moe_empty_tensor_1"], ["1:tc"])]})
ops, deps = expect_ok("allgather_zero")
check(not any(u.startswith("ag@") for u in ops), "zero-byte allgather emits no COMM ops")
check(deps.get("B@n0") == {"A@n0"}, f"B resolves through to local input, deps={sorted(deps.get('B@n0', ()))}")

# 25. AllGather with source outside the group fails loudly
print("allgather_bad_group")
write_case("allgather_bad_group",
           {0: [N("ag", "AllGather", net=90, group=[1, 2])],
            1: [N("C", "Linear", macs=8)],
            2: [N("D", "Linear", macs=8)]},
           {0: [G("ag", "AllGather", ["0:queries"], ["1:ag0_from0", "2:ag0_from0"])],
            1: [G("C", "Linear", ["1:ag0_from0"], ["1:tc"])],
            2: [G("D", "Linear", ["2:ag0_from0"], ["2:td"])]})
expect_fail("allgather_bad_group", "not in group")

# 26. AllGather outputs not covering the whole group fails loudly
print("allgather_bad_outputs")
write_case("allgather_bad_outputs",
           {0: [N("A", "Linear", macs=8), N("ag", "AllGather", net=90, group=[0, 1])],
            1: [N("C", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:shard0"]),
                G("ag", "AllGather", ["0:shard0"], ["0:ag0_self"])],
            1: [G("C", "Linear", ["1:decode10_moe_empty_tensor_1"], ["1:tc"])]})
expect_fail("allgather_bad_outputs", "allgather outputs != group")

# 27. Unicast: remote dst emits one transfer; self-send and zero-byte remote emit none
print("unicast_basic")
write_case("unicast_basic",
           {0: [N("A", "Linear", macs=8),
                N("uc1", "Unicast", net=28672, group=1),
                N("uc0", "Unicast", net=0, group=0),
                N("ucz", "Unicast", net=0, group=1),
                N("B", "Linear", macs=8)],
            1: [N("C", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:t", "0:t2"]),
                G("uc1", "Unicast", ["0:t"], ["1:uc_out"]),
                G("uc0", "Unicast", ["0:t2"], ["0:uc_self"]),
                G("ucz", "Unicast", ["0:t2"], ["1:ucz_out"]),
                G("B", "Linear", ["0:uc_self"], ["0:tb"])],
            1: [G("C", "Linear", ["1:uc_out"], ["1:tc"])]})
ops, deps = expect_ok("unicast_basic")
check("uc1@n0_d1" in ops, f"remote unicast emits one transfer: {sorted(u for u in ops if u.startswith('uc'))}")
check(deps.get("uc1@n0_d1") == {"A@n0"}, f"transfer waits on its input, deps={sorted(deps.get('uc1@n0_d1', ()))}")
check(not any(u.startswith(("uc0@", "ucz@")) for u in ops), "self-send and zero-byte unicast emit no COMM ops")
check(deps.get("C@n1") == {"uc1@n0_d1"}, f"C waits on the transfer, deps={sorted(deps.get('C@n1', ()))}")
check(deps.get("B@n0") == {"A@n0"}, f"B resolves through self-unicast to local input, deps={sorted(deps.get('B@n0', ()))}")

# 28. Unicast graph output prefix != group field: fail loudly
print("unicast_dst_mismatch")
write_case("unicast_dst_mismatch",
           {0: [N("A", "Linear", macs=8), N("uc", "Unicast", net=10, group=2)],
            1: [N("C", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:t"]), G("uc", "Unicast", ["0:t"], ["1:uc_out"])],
            1: [G("C", "Linear", ["1:uc_out"], ["1:tc"])]})
expect_fail("unicast_dst_mismatch", "unicast outputs")

# 29. Unicast packetization: k = ceil(bytes/bpp), consumer waits on all k packets
print("unicast_bpp")
write_case("unicast_bpp",
           {0: [N("A", "Linear", macs=8), N("uc", "Unicast", net=10, group=1)],
            1: [N("C", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:t"]), G("uc", "Unicast", ["0:t"], ["1:uc_out"])],
            1: [G("C", "Linear", ["1:uc_out"], ["1:tc"])]})
ops, deps = expect_ok("unicast_bpp", "--bytes_per_packet", "4")
want = {f"uc@n0_d1#{i}" for i in range(3)}
check(want <= set(ops), f"k=3 packets present: {sorted(u for u in ops if u.startswith('uc@'))}")
check(deps.get("C@n1") == want, f"C waits on all 3 packets, deps={sorted(deps.get('C@n1', ()))}")

# 30. Unicast group as a list (not a single dst id): fail loudly
print("unicast_bad_group")
write_case("unicast_bad_group",
           {0: [N("A", "Linear", macs=8), N("uc", "Unicast", net=10, group=[1])],
            1: [N("C", "Linear", macs=8)]},
           {0: [G("A", "Linear", [], ["0:t"]), G("uc", "Unicast", ["0:t"], ["1:uc_out"])],
            1: [G("C", "Linear", ["1:uc_out"], ["1:tc"])]})
expect_fail("unicast_bad_group", "not a single node")

# 31. naive-attention empty dispatch tensor is an exempt unmatched input (prefill allgather)
print("exempt_naive_empty")
write_case("exempt_naive_empty",
           {0: [N("ag", "AllGather", net=0, group=[0, 1])]},
           {0: [G("ag", "AllGather", ["0:decode10_attn_naive_ar_tp_out_empty_dispatch_tensor"],
                  ["0:ag0", "1:ag0"])]})
ops, _ = expect_ok("exempt_naive_empty")
check(set(ops) == set(), f"exempt input + zero bytes: no ops emitted, ops={sorted(ops)}")

shutil.rmtree(TMP, ignore_errors=True)
print("FAILURES:", len(fails))
sys.exit(1 if fails else 0)

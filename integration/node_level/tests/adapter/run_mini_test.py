"""Regression test for node_schedule.py: 3-node mini fixture, byte-exact DAGs.

Run from anywhere:  python tests/adapter/run_mini_test.py
Regenerate expectations after intended adapter changes:
  python node_schedule.py --nodes_dir tests/adapter/mini/nodes --graph_dir tests/adapter/mini/graph \
      --iter mini [--bytes_per_packet 8] --out tests/adapter/mini/expected[_bpp8].dag
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ADAPTER = os.path.join(HERE, "..", "..", "node_schedule.py")
MINI = os.path.join(HERE, "mini")


def run(bpp: int, expected: str) -> bool:
    out = os.path.join(MINI, "actual.dag")
    cmd = [sys.executable, ADAPTER,
           "--nodes_dir", os.path.join(MINI, "nodes"),
           "--graph_dir", os.path.join(MINI, "graph"),
           "--iter", "mini", "--bytes_per_packet", str(bpp), "--out", out]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        print(f"FAIL {expected}: adapter exited {r.returncode}\n{r.stderr}")
        return False
    with open(os.path.join(MINI, expected)) as fh:
        exp = fh.read()
    with open(out) as fh:
        act = fh.read()
    os.remove(out)
    if act == exp:
        print(f"PASS {expected}")
        return True
    a_lines, e_lines = act.splitlines(), exp.splitlines()
    for i, (a, e) in enumerate(zip(a_lines, e_lines)):
        if a != e:
            print(f"FAIL {expected}: first diff at line {i + 1}:\n  actual:   {a}\n  expected: {e}")
            return False
    print(f"FAIL {expected}: line count differs ({len(a_lines)} vs {len(e_lines)})")
    return False


ok = run(0, "expected.dag")
ok = run(8, "expected_bpp8.dag") and ok
sys.exit(0 if ok else 1)

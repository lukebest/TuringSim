#!/usr/bin/env python3
"""Unit tests for the Phase-0 calibration tools (stdlib only).

Run: python3 -m unittest discover -s noc-simulator/tools/tests -v
"""

import io
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import esl_shim  # noqa: E402
import event_diff  # noqa: E402

HEADER = "cycle,tx_id,event,node_role,channel,addr,bytes,eject_fail"


def canon(rows):
    """rows: list of tuples in canonical column order -> CSV text."""
    out = [HEADER]
    for r in rows:
        out.append(",".join(str(x) for x in r))
    return "\n".join(out) + "\n"


def write(tmp: Path, name: str, text: str) -> Path:
    p = tmp / name
    p.write_text(text, encoding="utf-8")
    return p


BASE = [
    (10, "TX1", "INJECT", "SRC0", "REQ", "0x1000", 64, 0),
    (30, "TX1", "EJECT", "HA0", "REQ", "0x1000", 64, 0),
    (42, "TX1", "COMPLETE", "SRC0", "DAT", "0x1000", 64, 0),
]


class TestCanonicalParsing(unittest.TestCase):
    def test_roundtrip(self):
        with tempfile.TemporaryDirectory() as d:
            p = write(Path(d), "a.csv", canon(BASE))
            ev = event_diff.load_canonical_csv(p)
        self.assertEqual(len(ev), 3)
        self.assertEqual(ev[0].cycle, 10)
        self.assertEqual(ev[0].tx_id, "TX1")
        self.assertEqual(ev[0].bytes, 64)
        self.assertEqual(ev[0].occurrence, 0)
        self.assertEqual(ev[2].event, "COMPLETE")

    def test_rejects_missing_column(self):
        with tempfile.TemporaryDirectory() as d:
            p = write(Path(d), "a.csv", "cycle,tx_id,event,node_role,channel,addr,bytes\n1,T,E,N,C,0,1\n")
            with self.assertRaises(ValueError):
                event_diff.load_canonical_csv(p)

    def test_rejects_extra_column(self):
        with tempfile.TemporaryDirectory() as d:
            p = write(Path(d), "a.csv", HEADER + ",deflections\n" +
                      "1,T,INJECT,N,C,0,1,0,7\n")
            with self.assertRaises(ValueError):
                event_diff.load_canonical_csv(p)

    def test_rejects_non_integer_cycle(self):
        with tempfile.TemporaryDirectory() as d:
            p = write(Path(d), "a.csv", HEADER + "\n1.5,T,INJECT,N,C,0,1,0\n")
            with self.assertRaises(ValueError):
                event_diff.load_canonical_csv(p)

    def test_rejects_unknown_event(self):
        with tempfile.TemporaryDirectory() as d:
            p = write(Path(d), "a.csv", HEADER + "\n1,T,TWIDDLE,N,C,0,1,0\n")
            with self.assertRaises(ValueError):
                event_diff.load_canonical_csv(p)

    def test_occurrence_indexes_repeats(self):
        rows = [
            (10, "TX1", "ARRIVE", "R0", "REQ", "0x0", 8, 0),
            (14, "TX1", "ARRIVE", "R1", "REQ", "0x0", 8, 0),
            (18, "TX1", "ARRIVE", "R2", "REQ", "0x0", 8, 0),
        ]
        with tempfile.TemporaryDirectory() as d:
            p = write(Path(d), "a.csv", canon(rows))
            ev = event_diff.load_canonical_csv(p)
        self.assertEqual([e.occurrence for e in ev], [0, 1, 2])


class TestDivergence(unittest.TestCase):
    def diff(self, ref_rows, ext_rows, tol=0):
        with tempfile.TemporaryDirectory() as d:
            r = write(Path(d), "r.csv", canon(ref_rows))
            e = write(Path(d), "e.csv", canon(ext_rows))
            return event_diff.find_divergences(
                event_diff.load_canonical_csv(r),
                event_diff.load_canonical_csv(e),
                tol)

    def test_identical_passes(self):
        self.assertEqual(self.diff(BASE, BASE), [])

    def test_cycle_shift(self):
        ext = [(c, t, v, n, ch, a, b, d) for (c, t, v, n, ch, a, b, d) in BASE]
        ext[1] = (33, "TX1", "EJECT", "HA0", "REQ", "0x1000", 64, 0)
        divs = self.diff(BASE, ext)
        self.assertEqual(len(divs), 1)
        self.assertEqual(divs[0].kind, "CYCLE_SHIFT")
        self.assertEqual(divs[0].tx_id, "TX1")
        self.assertEqual(divs[0].ext_cycle - divs[0].ref_cycle, 3)

    def test_tolerance_absorbs_small_shift(self):
        ext = list(BASE)
        ext[1] = (32, "TX1", "EJECT", "HA0", "REQ", "0x1000", 64, 0)
        self.assertEqual(self.diff(BASE, ext, tol=5), [])

    def test_eject_mismatch(self):
        ext = list(BASE)
        ext[2] = (42, "TX1", "COMPLETE", "SRC0", "DAT", "0x1000", 64, 2)
        divs = self.diff(BASE, ext)
        self.assertEqual(len(divs), 1)
        self.assertEqual(divs[0].kind, "EJECT_MISMATCH")
        self.assertEqual(divs[0].ext_eject, 2)

    def test_missing_and_extra(self):
        ext = BASE[:2]
        divs = self.diff(BASE, ext)
        self.assertEqual([d.kind for d in divs], ["MISSING_IN_EXT"])

        ext2 = BASE + [(99, "TX9", "INJECT", "SRC0", "REQ", "0x0", 64, 0)]
        divs2 = self.diff(BASE, ext2)
        self.assertEqual([d.kind for d in divs2], ["EXTRA_IN_EXT"])

    def test_first_divergence_is_earliest_cycle_not_file_order(self):
        ref = [
            (10, "TX1", "INJECT", "S", "REQ", "0x0", 8, 0),
            (50, "TX1", "COMPLETE", "S", "DAT", "0x0", 8, 0),
            (20, "TX2", "INJECT", "S", "REQ", "0x0", 8, 0),
        ]
        ext = [
            (10, "TX1", "INJECT", "S", "REQ", "0x0", 8, 0),
            (50, "TX1", "COMPLETE", "S", "DAT", "0x0", 8, 0),
            (21, "TX2", "INJECT", "S", "REQ", "0x0", 8, 0),
        ]
        divs = self.diff(ref, ext)
        self.assertEqual(len(divs), 1)
        self.assertEqual(divs[0].tx_id, "TX2")
        self.assertEqual(divs[0].sort_cycle, 20)

    def test_repeat_events_pair_by_occurrence(self):
        ref = [
            (10, "TX1", "ARRIVE", "R0", "REQ", "0x0", 8, 0),
            (14, "TX1", "ARRIVE", "R1", "REQ", "0x0", 8, 1),
        ]
        ext = [
            (10, "TX1", "ARRIVE", "R0", "REQ", "0x0", 8, 0),
            (15, "TX1", "ARRIVE", "R1", "REQ", "0x0", 8, 1),
        ]
        divs = self.diff(ref, ext)
        self.assertEqual(len(divs), 1)
        self.assertEqual(divs[0].occurrence, 1)


class TestSanitizer(unittest.TestCase):
    def test_redacts_code_and_paths(self):
        text = ("见 acme_router::arbitrate -> 返回;\n"
                "失败路径 /home/luke/Work/MoonSim/noc-simulator/src/x.cpp\n"
                "if (credit >= limit) 则放行\n"
                "内部代号 ZQ7X 出现\n")
        cleaned, warnings = event_diff.sanitize(text, ["ZQ7X"])
        for bad in ("::", "->", "/home/", "if (", "ZQ7X"):
            self.assertNotIn(bad, cleaned)
        self.assertGreaterEqual(len(warnings), 4)
        self.assertIn("[REDACTED", cleaned)

    def test_keeps_clean_chinese(self):
        text = "第 18 拍起外部比内部快 1 拍。"
        cleaned, warnings = event_diff.sanitize(text, [])
        self.assertEqual(cleaned.strip(), text.strip())
        self.assertEqual(warnings, [])


class TestReport(unittest.TestCase):
    def test_report_marks_fail_and_names_probe(self):
        with tempfile.TemporaryDirectory() as d:
            r = write(Path(d), "r.csv", canon(BASE))
            e = write(Path(d), "e.csv", canon(BASE[:2] + [(45, "TX1", "COMPLETE", "SRC0", "DAT", "0x1000", 64, 0)]))
            ref = event_diff.load_canonical_csv(r)
            ext = event_diff.load_canonical_csv(e)
        divs = event_diff.find_divergences(ref, ext)
        md, warnings = event_diff.build_report("NOC-01", ref, ext, divs, [])
        self.assertIn("NOC-01", md)
        self.assertIn("FAIL", md)
        self.assertIn("首条偏差", md)
        self.assertIn("CYCLE_SHIFT", md)
        self.assertEqual(warnings, [])

    def test_cli_exit_codes(self):
        with tempfile.TemporaryDirectory() as d:
            d = Path(d)
            r = write(d, "r.csv", canon(BASE))
            e = write(d, "e.csv", canon(BASE))
            out = d / "report.md"
            code = event_diff.main(["--probe", "X", "--ref", str(r), "--ext", str(e), "--out", str(out)])
            self.assertEqual(code, 0)
            self.assertTrue(out.exists())
            e2 = write(d, "e2.csv", canon(BASE[:2]))
            code = event_diff.main(["--probe", "X", "--ref", str(r), "--ext", str(e2),
                                    "--out", str(d / "r2.md")])
            self.assertEqual(code, 1)


class TestShim(unittest.TestCase):
    RAW = (
        "tick,pid,type,comp,port,pa,len,bounce\n"
        "14000,P7,SEND_REQ,acme_src_0,REQ,0x1000,64,0\n"
        "42000,P7,BOUNCE,acme_ha_0,REQ,0x1000,64,0\n"
    )

    MAP = {
        "format": "csv",
        "columns": {
            "cycle": "tick",
            "tx_id": "pid",
            "event": "type",
            "node_role": "comp",
            "channel": "port",
            "addr": "pa",
            "bytes": "len",
            "eject_fail": "bounce",
        },
        "time": {"unit": "ps", "ps_per_cycle": 1000},
        "event_alias": {"SEND_REQ": "INJECT", "BOUNCE": "EJECT"},
        "node_alias": {"acme_src_0": "SRC0", "acme_ha_0": "HA0"},
        "defaults": {},
    }

    def test_converts_and_converts_time(self):
        rows = esl_shim.parse_raw(self.RAW, self.MAP)
        evs, warns = esl_shim.convert_rows(rows, self.MAP)
        self.assertEqual([e["cycle"] for e in evs], [14, 42])
        self.assertEqual([e["event"] for e in evs], ["INJECT", "EJECT"])
        self.assertEqual([e["node_role"] for e in evs], ["SRC0", "HA0"])
        self.assertEqual(evs[0]["bytes"], 64)
        self.assertEqual(warns, [])

    def test_ns_unit_rounding(self):
        m = dict(self.MAP)
        m["time"] = {"unit": "ns", "ps_per_cycle": 1000}
        raw = "tick,pid,type,comp,port,pa,len,bounce\n1.5,P,SEND_REQ,c,REQ,0,64,0\n"
        evs, _ = esl_shim.convert_rows(esl_shim.parse_raw(raw, m), m)
        self.assertEqual(evs[0]["cycle"], 2)  # 1.5 -> round half up

    def test_rejects_unknown_event(self):
        raw = "tick,pid,type,comp,port,pa,len,bounce\n10,P,MYSTERY,c,REQ,0,64,0\n"
        with self.assertRaises(ValueError):
            esl_shim.convert_rows(esl_shim.parse_raw(raw, self.MAP), self.MAP)

    def test_defaults_fill_missing_columns(self):
        m = json.loads(json.dumps(self.MAP))
        del m["columns"]["eject_fail"]
        m["defaults"] = {"eject_fail": 0}
        rows = esl_shim.parse_raw(self.RAW, m)
        evs, _ = esl_shim.convert_rows(rows, m)
        self.assertEqual(evs[0]["eject_fail"], 0)

    def test_writes_canonical_csv(self):
        with tempfile.TemporaryDirectory() as d:
            d = Path(d)
            raw = write(d, "raw.csv", self.RAW)
            mpath = d / "map.json"
            mpath.write_text(json.dumps(self.MAP), encoding="utf-8")
            out = d / "canon.csv"
            code = esl_shim.main(["--in", str(raw), "--map", str(mpath), "--out", str(out)])
            self.assertEqual(code, 0)
            text = out.read_text(encoding="utf-8")
            self.assertTrue(text.startswith(event_diff.CANONICAL_HEADER))
            evs = event_diff.load_canonical_csv(out)
            self.assertEqual(len(evs), 2)

    def test_template_is_loadable(self):
        buf = io.StringIO()
        esl_shim.write_template(buf)
        tmpl = json.loads(buf.getvalue())
        self.assertEqual(set(tmpl["fields"]), set(event_diff.CANONICAL_FIELDS))


class TestFlitConverter(unittest.TestCase):
    HEADER = "time_ns,die,ring,channel,kind,size_bytes,txnid,flitid,addr,bridge"
    ROWS = [
        "3.0,1,0,REQ,DEV_IN,64,77,0,0x1000,5",
        "3.4,1,0,REQ,flit_in,64,77,0,0x1000,5",
        "4.2,1,0,REQ,flit_ejt,64,77,0,0x1000,6",
        "9.0,1,1,DAT,DEV_IN,64,78,3,0x2000,",
    ]

    def rows(self, text=None):
        import csv as _csv
        import io as _io
        text = text if text is not None else "\n".join([self.HEADER] + self.ROWS) + "\n"
        return list(_csv.DictReader(_io.StringIO(text)))

    def test_maps_kind_txn_and_node(self):
        import flit_to_canonical
        evs = flit_to_canonical.convert(self.rows(), ghz=2.8)
        self.assertEqual([e["event"] for e in evs], ["INJECT", "ARRIVE", "EJECT", "INJECT"])
        self.assertEqual([e["tx_id"] for e in evs], ["t77_f0", "t77_f0", "t77_f0", "t78_f3"])
        self.assertEqual(evs[0]["node_role"], "d1_r0_b5")
        self.assertEqual(evs[3]["node_role"], "d1_r1")
        self.assertEqual(evs[0]["cycle"], round(3.0 * 2.8))

    def test_window_filter(self):
        import flit_to_canonical
        evs = flit_to_canonical.convert(self.rows(), ghz=2.8, window_ns=(3.0, 4.0))
        self.assertEqual(len(evs), 2)

    def test_unknown_kind_rejected(self):
        import flit_to_canonical
        text = "\n".join([self.HEADER, "1.0,0,0,REQ,MY_KIND,64,1,0,0x0,1"]) + "\n"
        with self.assertRaises(ValueError):
            flit_to_canonical.convert(self.rows(text), ghz=2.8)


class TestShimTextMode(unittest.TestCase):
    """Free-form ESL lines: per-field regex, ordered event rules, pow2 byte counts."""

    MAP = {
        "format": "text",
        "fields": {
            "cycle": {"regex": r"^\s*(\d+)"},
            "tx_id": {"regex": r"\btask=(\d+)"},
            "node_role": {"regex": r"\bport=(\d+)"},
            "channel": {"regex": r"\b(REQ|RSP|SNP|DAT)\b"},
            "addr": {"regex": r"\b(?:addr|req_addr)=(0x[0-9a-fA-F]+)"},
            "bytes": {"regex": r"\bsize=(\d+)"},
        },
        "event_rules": [
            {"contains": "TOP RXREQ", "event": "ARRIVE"},
            {"regex": r"TX(REQ|SNP|RSP|DAT) succ", "event": "INJECT"},
            {"contains": "no credit", "event": "BLOCK"},
        ],
        "time": {"unit": "cycle"},
        "transforms": {"bytes": "pow2"},
        "defaults": {"eject_fail": 0},
    }

    RAW = (
        "1234 TOP RXREQ  task=7 port=12 sub=0 ch=REQ addr=0x1000 size=6\n"
        "1240 TOP TXREQ succ task=7 port=12 sub=0 ch=REQ addr=0x1000 size=6\n"
        "1300 TOP TXDAT no credit task=7 port=12 sub=0 ch=DAT req_addr=0x2000 size=6\n"
        "1301 unrelated chatter that carries no event\n"
    )

    def test_extracts_fields_and_events(self):
        rows = esl_shim.parse_raw(self.RAW, self.MAP)
        self.assertEqual(len(rows), 3)  # chatter dropped
        evs, _ = esl_shim.convert_rows(rows, self.MAP)
        self.assertEqual([e["event"] for e in evs], ["ARRIVE", "INJECT", "BLOCK"])
        self.assertEqual([e["cycle"] for e in evs], [1234, 1240, 1300])
        self.assertEqual(evs[0]["tx_id"], "7")
        self.assertEqual(evs[0]["node_role"], "12")
        self.assertEqual(evs[0]["channel"], "REQ")
        self.assertEqual(evs[0]["addr"], "0x1000")
        self.assertEqual(evs[0]["bytes"], 64)  # 2**6
        self.assertEqual(evs[2]["channel"], "DAT")
        self.assertEqual(evs[2]["addr"], "0x2000")

    def test_unmatched_lines_do_not_raise(self):
        rows = esl_shim.parse_raw("garbage line\n", self.MAP)
        self.assertEqual(rows, [])

    def test_rule_order_decides_event(self):
        m = json.loads(json.dumps(self.MAP))
        m["event_rules"] = [
            {"regex": r"TX(REQ|SNP|RSP|DAT)", "event": "BLOCK"},
            {"contains": "TOP RXREQ", "event": "ARRIVE"},
        ]
        rows = esl_shim.parse_raw("1 TOP TXREQ succ task=1 port=1 ch=REQ addr=0x0 size=6\n", m)
        evs, _ = esl_shim.convert_rows(rows, m)
        # The earlier (broader) rule wins even though both could match a TX line.
        self.assertEqual(evs[0]["event"], "BLOCK")


class TestAddrKeying(unittest.TestCase):
    """Two simulators allocate unrelated transaction ids; only the stimulus is shared."""

    def _log(self, txids):
        rows = []
        for addr, tx in zip(("0x1000", "0x2000"), txids):
            rows.append((10, tx, "INJECT", "SRC0", "REQ", addr, 64, 0))
            rows.append((40, tx, "ARRIVE", "HA0", "REQ", addr, 64, 0))
        return rows

    def diff(self, mode):
        with tempfile.TemporaryDirectory() as d:
            r = write(Path(d), "r.csv", canon(self._log(("1", "2"))))
            e = write(Path(d), "e.csv", canon(self._log(("101", "102"))))
            return event_diff.find_divergences(
                event_diff.load_canonical_csv(r),
                event_diff.load_canonical_csv(e),
                key=mode)

    def test_tx_id_mode_cannot_pair_different_allocators(self):
        self.assertGreater(len(self.diff("tx_id")), 0)

    def test_addr_mode_pairs_across_simulators(self):
        self.assertEqual(self.diff("addr"), [])


class TestRealHhaSample(unittest.TestCase):
    REPO = Path(__file__).resolve().parents[3]
    SAMPLE = REPO / "docs/calibration/sample_400.txt"
    MAP = REPO / "docs/calibration/esl_field_map.template.json"

    @unittest.skipUnless(SAMPLE.exists() and MAP.exists(), "HHA sample not present")
    def test_parses_real_debug_log(self):
        import esl_shim
        m = esl_shim.load_map(self.MAP)
        rows = esl_shim.parse_raw(self.SAMPLE.read_text(encoding="utf-8"), m, "HHA63")
        evs, _ = esl_shim.convert_rows(rows, m)
        self.assertGreater(len(evs), 10)
        self.assertTrue(all(e["node_role"].startswith("HHA63") for e in evs))
        self.assertTrue(any(e["bytes"] == 64 for e in evs))
        self.assertTrue(any(e["addr"].startswith("0x") for e in evs))
        self.assertEqual([e["cycle"] for e in evs],
                         sorted(e["cycle"] for e in evs))

    @unittest.skipUnless(SAMPLE.exists() and MAP.exists(), "HHA sample not present")
    def test_noise_lines_are_dropped(self):
        """require=[addr,channel] must keep only real request-path events.

        Before the anchored rules, the same sample produced 74 rows of which 50 had
        bytes=1 and 11 had channel=NA — those were detail blobs, not events.
        """
        import esl_shim
        m = esl_shim.load_map(self.MAP)
        text = self.SAMPLE.read_text(encoding="utf-8")
        rows = esl_shim.parse_raw(text, m, "HHA63")
        evs, _ = esl_shim.convert_rows(rows, m)
        raw_lines = sum(1 for ln in text.splitlines() if ln.strip())
        self.assertLess(len(evs), raw_lines // 4)
        self.assertTrue(all(e["addr"] not in ("", "0", "0x0") for e in evs))
        self.assertTrue(all(e["channel"] in ("REQ", "RSP", "SNP", "DAT") for e in evs))
        self.assertTrue(all(e["bytes"] == 64 for e in evs))


class TestFlitAddressAndArrival(unittest.TestCase):
    """Two facts learned from a real single-transaction run."""

    HEADER = "time_ns,die,ring,channel,kind,size_bytes,txnid,flitid,addr,bridge,ha_id"
    ROWS = [
        "1.0,0,0,REQ,DEV_IN,64,9,0,0xABC,br,",     # injected at the source NI
        "2.0,0,0,REQ,flit_in,0,9,0,0x0,,",         # later hop, addr omitted by the trace
        "3.0,0,0,REQ,DEV_IN,64,9,0,0xABC,br,63",   # arrives at HHA 63
    ]

    def rows(self):
        import csv as _csv
        import io as _io
        text = "\n".join([self.HEADER] + self.ROWS) + "\n"
        return list(_csv.DictReader(_io.StringIO(text)))

    def test_dev_in_at_ha_is_arrival_not_injection(self):
        import flit_to_canonical
        evs = flit_to_canonical.convert(self.rows(), ghz=1.0)
        self.assertEqual([e["event"] for e in evs], ["INJECT", "ARRIVE", "ARRIVE"])

    def test_address_is_carried_to_later_hops(self):
        import flit_to_canonical
        evs = flit_to_canonical.convert(self.rows(), ghz=1.0)
        self.assertEqual([e["addr"] for e in evs], ["0xABC", "0xABC", "0xABC"])

    def test_scope_ha_keeps_only_the_memory_boundary(self):
        """The HHA log sees one event per request; ring hops must be filtered out."""
        import flit_to_canonical
        evs = flit_to_canonical.convert(self.rows(), ghz=1.0, scope="ha")
        self.assertEqual(len(evs), 1)
        self.assertEqual(evs[0]["event"], "ARRIVE")
        self.assertEqual(evs[0]["addr"], "0xABC")


class TestAlign(unittest.TestCase):
    def test_rebases_each_log_to_zero(self):
        evs = [event_diff.Event(100, "A", "INJECT", "N", "REQ", "0x1", 8, 0),
               event_diff.Event(130, "A", "ARRIVE", "N", "REQ", "0x1", 8, 0)]
        out = event_diff.align_to_first(evs)
        self.assertEqual([e.cycle for e in out], [0, 30])

    def test_align_makes_independent_origins_comparable(self):
        ref = [event_diff.Event(5000, "A", "INJECT", "N", "REQ", "0x1", 8, 0),
               event_diff.Event(5040, "A", "ARRIVE", "N", "REQ", "0x1", 8, 0)]
        ext = [event_diff.Event(7, "A", "INJECT", "N", "REQ", "0x1", 8, 0),
               event_diff.Event(47, "A", "ARRIVE", "N", "REQ", "0x1", 8, 0)]
        self.assertNotEqual(event_diff.find_divergences(ref, ext), [])
        self.assertEqual(
            event_diff.find_divergences(event_diff.align_to_first(ref),
                                        event_diff.align_to_first(ext)), [])


class TestRealFlitLog(unittest.TestCase):
    """Per-flit ring log: records are concatenated on one physical line."""

    REPO = Path(__file__).resolve().parents[3]
    SAMPLE = REPO / "docs/calibration/promptD_output.md"
    MAP = REPO / "docs/calibration/esl_flit_map.json"

    @unittest.skipUnless(SAMPLE.exists() and MAP.exists(), "flit sample not present")
    def test_splits_concatenated_records(self):
        import esl_shim
        m = esl_shim.load_map(self.MAP)
        evs, _ = esl_shim.convert_rows(
            esl_shim.parse_raw(self.SAMPLE.read_text(encoding="utf-8"), m, "D1"), m)
        kinds = [e["event"] for e in evs]
        self.assertEqual(len(evs), 16)
        self.assertEqual(kinds.count("INJECT"), 2)
        self.assertEqual(kinds.count("ARRIVE"), 13)
        self.assertEqual(kinds.count("EJECT"), 1)

    @unittest.skipUnless(SAMPLE.exists() and MAP.exists(), "flit sample not present")
    def test_inject_to_eject_latency(self):
        import esl_shim
        m = esl_shim.load_map(self.MAP)
        evs, _ = esl_shim.convert_rows(
            esl_shim.parse_raw(self.SAMPLE.read_text(encoding="utf-8"), m, "D1"), m)
        f21 = [e for e in evs if e["tx_id"] == "21"]
        inj = next(e["cycle"] for e in f21 if e["event"] == "INJECT")
        ejt = next(e["cycle"] for e in f21 if e["event"] == "EJECT")
        self.assertEqual(inj, 1881)
        self.assertEqual(ejt, 1898)
        self.assertEqual(ejt - inj, 17)
        self.assertEqual(sum(1 for e in f21 if e["event"] == "ARRIVE"), 7)

    @unittest.skipUnless(SAMPLE.exists() and MAP.exists(), "flit sample not present")
    def test_destination_id_is_carried_in_addr(self):
        """tgtid encodes (die << 16) | port; it is the only node id the flit log has."""
        import esl_shim
        m = esl_shim.load_map(self.MAP)
        evs, _ = esl_shim.convert_rows(
            esl_shim.parse_raw(self.SAMPLE.read_text(encoding="utf-8"), m, "D1"), m)
        addrs = {e["addr"] for e in evs if e["addr"]}
        self.assertEqual(addrs, {"0x1004a"})
        self.assertEqual(0x1004a >> 16, 1)      # die
        self.assertEqual(0x1004a & 0xFFFF, 0x4a)  # port


class TestPerDieClock(unittest.TestCase):
    """Top and bottom dies run at 2.5 and 1.8 GHz; one constant shifts cross-die compares."""

    HEADER = "time_ns,die,ring,channel,kind,size_bytes,txnid,flitid,addr,bridge,ha_id"
    ROWS = ["10.0,1,0,REQ,DEV_IN,64,1,0,0x100,br,",
            "10.0,0,0,REQ,DEV_IN,64,2,0,0x200,br,"]

    def rows(self):
        import csv as _csv
        import io as _io
        return list(_csv.DictReader(
            _io.StringIO("\n".join([self.HEADER] + self.ROWS) + "\n")))

    def test_die_chooses_the_clock(self):
        import flit_to_canonical
        evs = flit_to_canonical.convert(self.rows())
        by_tx = {e["tx_id"]: e["cycle"] for e in evs}
        self.assertEqual(by_tx["t2_f0"], 18)   # bottom: 10 ns x 1.8
        self.assertEqual(by_tx["t1_f0"], 25)   # top:    10 ns x 2.5

    def test_uniform_override_still_works(self):
        import flit_to_canonical
        evs = flit_to_canonical.convert(self.rows(), ghz=2.8)
        self.assertEqual(sorted(e["cycle"] for e in evs), [28, 28])


class TestEndToEnd(unittest.TestCase):
    def test_shim_to_diff_pass(self):
        raw_a = "tick,pid,type,comp,port,pa,len\n10000,P1,SEND_REQ,src_0,REQ,0x40,64\n30000,P1,DONE,src_0,DAT,0x40,64\n"
        raw_b = raw_a
        m = {
            "format": "csv",
            "columns": {"cycle": "tick", "tx_id": "pid", "event": "type",
                        "node_role": "comp", "channel": "port", "addr": "pa",
                        "bytes": "len"},
            "time": {"unit": "ps", "ps_per_cycle": 1000},
            "event_alias": {"SEND_REQ": "INJECT", "DONE": "COMPLETE"},
            "defaults": {"eject_fail": 0},
        }
        with tempfile.TemporaryDirectory() as d:
            d = Path(d)
            evs_a, _ = esl_shim.convert_rows(esl_shim.parse_raw(raw_a, m), m)
            evs_b, _ = esl_shim.convert_rows(esl_shim.parse_raw(raw_b, m), m)
            pa = esl_shim.write_canonical(evs_a, d / "a.csv")
            pb = esl_shim.write_canonical(evs_b, d / "b.csv")
            a = event_diff.load_canonical_csv(pa)
            b = event_diff.load_canonical_csv(pb)
        self.assertEqual(event_diff.find_divergences(a, b), [])


class TestSocCalibToolchain(unittest.TestCase):
    def test_sanitize_check_blocks_code_paths_and_oversize(self):
        import sanitize_check
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            clean = write(dp, "ok.md", "# Report\n| Stage | Mean |\n| --- | ---: |\n| s1 | 4.2 |\n")
            errs, _ = sanitize_check.audit_file(clean)
            self.assertEqual(errs, [])

            bad_code = write(dp, "bad1.md", "if (x > 0) { foo->bar(); }\n")
            errs, _ = sanitize_check.audit_file(bad_code)
            self.assertTrue(len(errs) > 0)

            bad_path = write(dp, "bad2.md", "see /home/user/esl/MODEL/foo.cpp\n")
            errs, _ = sanitize_check.audit_file(bad_path)
            self.assertTrue(len(errs) > 0)

            big = write(dp, "big.md", "x" * 1000000)
            errs, _ = sanitize_check.audit_file(big, max_bytes=900 * 1024)
            self.assertTrue(any("exceeds" in e for e in errs))

    def test_cfg_audit_detects_value_mismatch_negative_test(self):
        import cfg_audit
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            (dp / "parameter_base").mkdir(parents=True)
            (dp / "parameter_AI_top").mkdir(parents=True)
            (dp / "parameter_AI_bottom").mkdir(parents=True)
            (dp / "parameter_base/3Dio.cfg").write_text("p_frequency 2.5\np_req_trans_latency 6\n", encoding="utf-8")
            (dp / "parameter_AI_top/coalesce_buffer.cfg").write_text("p_lock_table_capacity=384\n", encoding="utf-8")
            (dp / "parameter_AI_bottom/L2Buf.csv").write_text("bank_cnt 8\n", encoding="utf-8")
            repo = Path(__file__).resolve().parents[3]
            out = dp / "out"
            rep = cfg_audit.run_audit(dp, repo, out)
            by_mod = {m["module"]: m for m in rep["modules"]}
            self.assertTrue(by_mod["3dio"]["esl_found"])
            diffs = {x["key"]: (x["moon"], x["esl"]) for x in by_mod["3dio"]["diffs"]}
            self.assertIn("p_req_trans_latency", diffs)
            self.assertEqual(diffs["p_req_trans_latency"], ("4", "6"))

    def test_soc_calib_diff_baseline_and_negative_stage_shift(self):
        import soc_calib_diff
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            rdir = dp / "moon"
            tdir = rdir / "trace"
            tdir.mkdir(parents=True)
            (rdir / "statistics_test").write_text("drained 1\nleakedFlits 0\nstimInjected 1\nstimResponses 1\n",
                                                 encoding="utf-8")
            (tdir / "calib_events.csv").write_text(
                "time_ns,stage,die,mod_id,tx_id,down_id,ch,op,addr,bytes,aux\n"
                "10.00,STIM_INJ,1,0,1,0,req,4,0x9040000000,128,0\n"
                "14.00,COC_RX,1,0,1,0,req,4,0x9040000000,128,0\n"
                "14.00,COC_MERGE,1,0,1,10,req,4,0x9040000000,128,1\n"
                "16.00,COC_TX_IO,1,0,0,10,snp,0,0x9040000000,128,1\n"
                "16.40,DIO3D_RX,1,0,10,100,snp,0,0x9040000000,128,0\n"
                "20.40,DIO3D_TX,0,2,10,100,snp,0,0x9040000000,128,10\n"
                "26.00,HA_RX,0,5,10,1,snp,0,0x9040000000,128,0\n"
                "52.00,HA_TX,0,5,10,1,dat,1028,0x9040000000,128,0\n"
                "62.00,COC_TX_UP,1,0,1,10,dat,1028,0x9040000000,128,0\n"
                "66.00,STIM_DONE,1,0,1,0,dat,1028,0x9040000000,128,0\n",
                encoding="utf-8",
            )
            s_ref = soc_calib_diff.summarize_moon(rdir)
            self.assertAlmostEqual(s_ref["stages"]["s2_coc_fwd_ns"]["mean"], 2.0, places=3)
            self.assertAlmostEqual(s_ref["stages"]["s5_ha_mem_ns"]["mean"], 26.0, places=3)

            # Inject a +10 ns HHA latency fault and verify negative test catches exact stage.
            s_bad = json.loads(json.dumps(s_ref))
            s_bad["stages"]["s5_ha_mem_ns"]["mean"] = 36.0
            cmp_res = soc_calib_diff.compare_moon_vs_stages(s_ref, s_bad, tol_pct=5.0)
            self.assertFalse(cmp_res["passed"])
            self.assertEqual(cmp_res["first_divergent_stage"], "s5_ha_mem_ns")

    def test_cfg_audit_strips_semicolons_brackets_csv_and_passes_sanitize(self):
        import cfg_audit
        import sanitize_check
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            (dp / "parameter_base").mkdir(parents=True)
            (dp / "parameter_AI_top").mkdir(parents=True)
            (dp / "parameter_AI_bottom/HBM").mkdir(parents=True)
            (dp / "parameter_base/3Dio.cfg").write_text(
                "p_frequency = 2.5;\np_perf_log_enable = true;\np_sub_channel_cnt = [1, 2, 1, 2];\n"
                "p_req_trans_latency = 4;\n",
                encoding="utf-8",
            )
            (dp / "parameter_AI_top/coalesce_buffer.cfg").write_text(
                "p_tag_enable = false;\np_lock_table_capacity = 96;\np_cache_rd_lat = 9;\np_tx_req_buffer_size = 4;\n",
                encoding="utf-8",
            )
            (dp / "parameter_AI_bottom/L2Buf.csv").write_text(
                "bank_cnt,bank_group_cnt,l2b_clk_frequency\n8,2,1.8\n",
                encoding="utf-8",
            )
            (dp / "parameter_AI_bottom/HBM/hbmsystem.ini").write_text(
                'DDR_TYPE = "hbm3";\nTDM_BYP = 1;\nRL = 99;\n',
                encoding="utf-8",
            )
            repo = Path(__file__).resolve().parents[3]
            out = dp / "out"
            rep = cfg_audit.run_audit(dp, repo, out)
            by_mod = {m["module"]: m for m in rep["modules"]}
            self.assertEqual(by_mod["3dio"]["diff_count"], 0)
            self.assertEqual(by_mod["coc"]["diff_count"], 0)
            self.assertEqual(by_mod["l2buffer"]["diff_count"], 0)
            hbm_diffs = {x["key"]: (x["moon"], x["esl"]) for x in by_mod["hbm"]["diffs"]}
            self.assertIn("RL", hbm_diffs)
            self.assertEqual(hbm_diffs["RL"], ("57", "99"))
            self.assertNotIn("DDR_TYPE", hbm_diffs)
            for fname in ("CONFIG_DIFF.json", "CONFIG_DIFF.md"):
                errs, _ = sanitize_check.audit_file(out / fname)
                self.assertEqual(errs, [], f"{fname} failed sanitize: {errs}")

    def test_flit_map_skips_records_missing_tx_id(self):
        import esl_shim
        map_path = Path(__file__).resolve().parents[3] / "docs/calibration/esl_flit_map.json"
        m = esl_shim.load_map(map_path)
        raw_log = (
            '[10.0 ns][DEBUG] ManyRing_D1_0 pushFlitToIn Time : 25 {"channel":"REQ","tgtid":"0x1004a"} flitID : 42 '
            '[12.0 ns][DEBUG] ManyRing_D1_0 pushFlitToIn Time : 30 {"channel":"REQ"} '
        )
        evs, _ = esl_shim.convert_rows(esl_shim.parse_raw(raw_log, m, "D1"), m)
        self.assertEqual(len(evs), 1)
        self.assertEqual(evs[0]["tx_id"], "42")
        self.assertEqual(evs[0]["cycle"], 25)

    def test_soc_calib_diff_subdir_sniffing_and_sanitized_schemas(self):
        import soc_calib_diff
        import sanitize_check
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            moon = dp / "moon"
            (moon / "trace").mkdir(parents=True)
            (moon / "statistics_t").write_text(
                "drained 1\nleakedFlits 0\nstimInjected 1\nstimResponses 1\n"
                "haReadsIn 1\nhaTagHit 1\nhaTagMiss 0\nhaHbmRdReqs 0\n",
                encoding="utf-8",
            )
            (moon / "trace/calib_events.csv").write_text(
                "time_ns,stage,die,mod_id,tx_id,down_id,ch,op,addr,bytes,aux\n"
                "10.00,STIM_INJ,1,0,1,0,req,4,0x9040000000,64,0\n"
                "20.00,STIM_DONE,1,0,1,0,dat,1028,0x9040000000,64,0\n",
                encoding="utf-8",
            )
            esl = dp / "esl"
            for sub in ("HALog", "L2Log", "HBMCLog", "CoalesceLog", "3DioLog", "SllcLog", "RingLog_perf"):
                (esl / sub).mkdir(parents=True)
            (esl / "D1_debug.txt").write_text(
                '[10.0 ns][DEBUG] ManyRing_D1_0 pushFlitToIn Time : 25 flitID : 1 '
                '[10.4 ns][DEBUG] ManyRing_D1_0 sendFlit to direction 1 Time : 26 flitID : 1 '
                '[10.8 ns][DEBUG] ManyRing_D1_0 pushFlitToOutputBuffer Time : 27 flitID : 1',
                encoding="utf-8",
            )
            (esl / "HALog/ha0.log").write_text(
                "TOP RXREQ addr=0x9040000000 <REQ,0> tgtid=0x1; // if (a) { b->c(); } /home/u/esl/MODEL/x.cpp\n"
                "DDR_INTF TX CMD SUCC RD\n",
                encoding="utf-8",
            )
            (esl / "L2Log/l2.log").write_text("set = 0x10 hit ai TAG = 1\nset = 0x20 hit ai TAG = 0\n", encoding="utf-8")
            (esl / "HBMCLog/hbm.csv").write_text("cycle,ch_num,rd_cnt,wr_cnt\n100,0,5,2\n200,0,3,1\n", encoding="utf-8")
            (esl / "CoalesceLog/coc.csv").write_text("Cycle,Channel,MergeSucc\n100,REQ,4\n200,REQ,6\n", encoding="utf-8")
            (esl / "3DioLog/dio.log").write_text("cbusy_level=2;\n", encoding="utf-8")
            (esl / "SllcLog/sllc.csv").write_text("cycle,tx_flits\n100,12\n", encoding="utf-8")
            (esl / "RingLog_perf/ring.csv").write_text("Cycle,Channel,UPOutFail,DNOutFail\n100,REQ,2,1\n", encoding="utf-8")
            out = dp / "out"
            rc = soc_calib_diff.main(["--case", "t", "--moon", str(moon), "--esl-logs", str(esl), "--out-dir", str(out)])
            self.assertEqual(rc, 0)
            diff_json = json.loads((out / "DIFF_t.json").read_text(encoding="utf-8"))
            esum = diff_json["esl_summary"]
            self.assertNotIn("other", esum["file_kinds"])
            self.assertEqual(esum["l2_hit"], 1)
            self.assertEqual(esum["l2_miss"], 1)
            self.assertEqual(esum["ring_hops"], 1)
            self.assertEqual(esum["ring_inject"], 1)
            self.assertEqual(esum["ring_eject"], 1)
            self.assertEqual(esum["ring_ejt_fail"], 3)
            self.assertEqual(esum["perf_csv_sums"]["coc"]["MergeSucc"], 10)
            self.assertEqual(esum["perf_csv_sums"]["hbmc"]["rd_cnt"], 8)
            self.assertIn("ha", esum["log_schemas"])
            for fname in ("DIFF_t.json", "REPORT_t.md"):
                errs, _ = sanitize_check.audit_file(out / fname)
                self.assertEqual(errs, [], f"{fname} failed sanitize: {errs}")

    def test_soc_calib_diff_4000_addrs_bounded_under_256k(self):
        import soc_calib_diff
        import sanitize_check
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            moon = dp / "moon"
            (moon / "trace").mkdir(parents=True)
            (moon / "statistics_t").write_text("drained 1\nleakedFlits 0\nstimInjected 1\nstimResponses 1\n", encoding="utf-8")
            (moon / "trace/calib_events.csv").write_text(
                "time_ns,stage,die,mod_id,tx_id,down_id,ch,op,addr,bytes,aux\n"
                "10.00,STIM_INJ,1,0,1,0,req,4,0x9040000000,64,0\n"
                "20.00,STIM_DONE,1,0,1,0,dat,1028,0x9040000000,64,0\n",
                encoding="utf-8",
            )
            flit_lines = ["time_ns,die,ring,channel,kind,size_bytes,txnid,flitid,addr,bridge,ha_id,partition_id"]
            for i in range(4200):
                addr = f"0x{0x9000000000 + i * 512:x}"
                flit_lines.append(f"10.0,1,0,REQ,DEV_IN,64,{i},{i},{addr},br,{i % 188},1")
            (moon / "trace/flit.csv").write_text("\n".join(flit_lines) + "\n", encoding="utf-8")

            esl = dp / "esl"
            (esl / "HALog").mkdir(parents=True)
            (esl / "HALog/ha0.log").write_text("TOP RXREQ addr=0x9000000000 <REQ,0> tgtid=0x1\n", encoding="utf-8")
            out = dp / "out"
            rc = soc_calib_diff.main(["--case", "big", "--moon", str(moon), "--esl-logs", str(esl), "--out-dir", str(out)])
            self.assertEqual(rc, 0)
            jp = out / "DIFF_big.json"
            self.assertLessEqual(jp.stat().st_size, 256 * 1024)
            diff_json = json.loads(jp.read_text(encoding="utf-8"))
            self.assertEqual(diff_json["routing_channel_check"]["total"], 4200)
            errs, _ = sanitize_check.audit_file(jp)
            self.assertEqual(errs, [], f"DIFF_big.json failed sanitize: {errs}")

    def test_soc_calib_diff_skip_ring_debug_and_tail_perf(self):
        import soc_calib_diff
        import sanitize_check
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            moon = dp / "moon"
            (moon / "trace").mkdir(parents=True)
            (moon / "statistics_t").write_text(
                "drained 1\nleakedFlits 0\nstimInjected 1\nstimResponses 1\n"
                "cocLockTableFull 7\ndie1_FlitInjections 10\ndie1_HighwayValidUtilization 0.25\n"
                "die0_HighwayValidUtilization 0.5\n",
                encoding="utf-8",
            )
            (moon / "trace/calib_events.csv").write_text(
                "time_ns,stage,die,mod_id,tx_id,down_id,ch,op,addr,bytes,aux\n"
                "10.00,STIM_INJ,1,0,1,0,req,4,0x9040000000,64,0\n"
                "20.00,STIM_DONE,1,0,1,0,dat,1028,0x9040000000,64,0\n",
                encoding="utf-8",
            )
            esl = dp / "esl"
            for sub in ("CoalesceLog", "3DioLog", "L2Log", "HBMCLog", "SllcLog"):
                (esl / sub).mkdir(parents=True)
            (esl / "D1_debug.txt").write_text(
                '[10.0 ns][DEBUG] ManyRing_D1_0 sendFlit to direction 1 Time : 26 flitID : 1',
                encoding="utf-8",
            )
            (esl / "CoalesceLog/coc0.log").write_text("================================================================================\ncurrent time: 500,\nTotal coalesce succ: 12\n", encoding="utf-8")
            (esl / "3DioLog/dio0.log").write_text("current time: 500\nTotal req flits: 8\ncbusy_level=1\n", encoding="utf-8")
            (esl / "L2Log/l2_0.log").write_text("Current Time:500\nTotal Rx ha snp cnt: 3\ntag hit: 5\n", encoding="utf-8")
            (esl / "HBMCLog/hbm0.log").write_text("READ 4\nROW_HIT\n", encoding="utf-8")
            (esl / "SllcLog/sllc0.log").write_text("[10 ns] [INFO] Period IN REQ BW: 1.2 GBps REQ Flit: 15\n", encoding="utf-8")
            out = dp / "out"
            rc = soc_calib_diff.main([
                "--case", "skip", "--skip-ring-debug", "--moon", str(moon), "--esl-logs", str(esl), "--out-dir", str(out)
            ])
            self.assertEqual(rc, 0)
            diff_json = json.loads((out / "DIFF_skip.json").read_text(encoding="utf-8"))
            esum = diff_json["esl_summary"]
            self.assertTrue(esum["ring_debug_skipped"])
            self.assertEqual(esum["file_kinds"]["ring_debug"], 1)
            self.assertEqual(esum["ring_hops"], 0)
            self.assertEqual(esum["text_perf_sums"]["coc"]["Total_coalesce_succ"], 12)
            self.assertEqual(esum["text_perf_sums"]["sllc"]["REQ_Flit"], 15)
            self.assertEqual(diff_json["moon"]["counters"]["cocLockTableFull"], 7)
            self.assertEqual(diff_json["moon"]["counters"]["topFlitInjections"], 10)
            self.assertAlmostEqual(diff_json["moon"]["counters"]["topHighwayValidUtilAvg"], 0.25)
            self.assertIn("coc_tail", esum["log_schemas"])
            for fname in ("DIFF_skip.json", "REPORT_skip.md"):
                errs, _ = sanitize_check.audit_file(out / fname)
                self.assertEqual(errs, [], f"{fname} failed sanitize: {errs}")

    def test_cfg_audit_3col_csv_and_unparsed_hint(self):
        import cfg_audit
        import sanitize_check
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            (dp / "parameter_base").mkdir(parents=True)
            (dp / "parameter_AI_bottom").mkdir(parents=True)
            (dp / "parameter_AI_bottom/L2Buf.csv").write_text(
                "key,value,description\nbank_cnt,8,number of banks\nbank_group_cnt,2,groups\nl2b_clk_frequency,1.8,GHz\n",
                encoding="utf-8",
            )
            (dp / "parameter_base/3Dio.cfg").write_text("; ; {}\n", encoding="utf-8")
            repo = Path(__file__).resolve().parents[3]
            out = dp / "out"
            rep = cfg_audit.run_audit(dp, repo, out)
            by_mod = {m["module"]: m for m in rep["modules"]}
            self.assertEqual(by_mod["l2buffer"]["matched_count"], 3)
            self.assertEqual(by_mod["l2buffer"]["diff_count"], 0)
            self.assertIn("unparsed_hint", by_mod["3dio"])
            for fname in ("CONFIG_DIFF.json", "CONFIG_DIFF.md"):
                errs, _ = sanitize_check.audit_file(out / fname)
                self.assertEqual(errs, [], f"{fname} failed sanitize: {errs}")

    def test_flit_to_canonical_ring_scope_window_filters_streaming(self):
        import flit_to_canonical
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            tdir = dp / "trace"
            tdir.mkdir(parents=True)
            (tdir / "hop.csv").write_text(
                "time_ns,die,ring,cs,dir,channel,txnid,flitid,srcid,tgtid\n"
                "5.0,1,0,1,0,req,10,100,65536,80\n"
                "12.0,1,0,2,0,req,11,101,65536,80\n"
                "18.0,1,0,3,0,req,12,102,65536,81\n"
                "25.0,0,0,4,0,req,11,101,65536,80\n"
                "5000.0,0,0,5,0,req,99,999,65536,82\n",
                encoding="utf-8",
            )
            out_csv = dp / "win.csv"
            rc = flit_to_canonical.main([
                "--trace-dir", str(tdir), "--scope", "ring", "--window-ns", "10.0:20.0", "--out", str(out_csv)
            ])
            self.assertEqual(rc, 0)
            evs = event_diff.load_canonical_csv(out_csv)
            self.assertEqual([e.tx_id for e in evs], ["11", "12"])
            # Flit 101 lands on die 0 at 25.0 ns (within tail lookahead), so dest_die=0 (tgt 0x50).
            self.assertEqual(evs[0].addr, "0x50")
            self.assertEqual(evs[1].addr, "0x10051")

    def test_soc_calib_diff_hbmc_tail_above_end_and_esl_from_diff(self):
        import soc_calib_diff
        import sanitize_check
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            moon = dp / "moon"
            (moon / "trace").mkdir(parents=True)
            (moon / "statistics_t").write_text(
                "drained 1\nleakedFlits 0\nstimInjected 1\nstimResponses 1\n"
                "haReadsIn 5\nhaHbmRdReqs 5\n",
                encoding="utf-8",
            )
            (moon / "trace/calib_events.csv").write_text(
                "time_ns,stage,die,mod_id,tx_id,down_id,ch,op,addr,bytes,aux\n"
                "10.00,STIM_INJ,1,0,1,0,req,4,0x9040000000,64,0\n"
                "20.00,STIM_DONE,1,0,1,0,dat,1028,0x9040000000,64,0\n",
                encoding="utf-8",
            )
            (moon / "trace/flit.csv").write_text(
                "time_ns,die,ring,channel,kind,size_bytes,txnid,flitid,addr,bridge,ha_id,partition_id\n"
                "10.0,1,0,REQ,DEV_IN,64,1,1,0x9040000000,br,5,1\n",
                encoding="utf-8",
            )
            esl = dp / "esl"
            for sub in ("HALog", "HBMCLog"):
                (esl / sub).mkdir(parents=True)
            (esl / "HALog/ha0.log").write_text(
                "TOP RXREQ addr=0x9040000000 <REQ,0> tgtid=0x1\n"
                "DDR_INTF TX CMD SUCC RD\n",
                encoding="utf-8",
            )
            (esl / "HBMCLog/hbm0.log").write_text(
                "[10 ns] [INFO] ======================================== START ========================================\n"
                "Total Read Cmd: 42\n"
                "Total Row Hit: 30\n"
                "========================================= END =========================================\n",
                encoding="utf-8",
            )
            out1 = dp / "out1"
            rc1 = soc_calib_diff.main(["--case", "c", "--moon", str(moon), "--esl-logs", str(esl), "--out-dir", str(out1)])
            self.assertEqual(rc1, 0)
            diff1 = json.loads((out1 / "DIFF_c.json").read_text(encoding="utf-8"))
            self.assertEqual(diff1["esl_summary"]["text_perf_sums"]["hbmc"]["Total_Read_Cmd"], 42)
            self.assertTrue(any("Total Read Cmd" in ln for ln in diff1["esl_summary"]["log_schemas"]["hbmc_tail"][0]["sample_lines"]))

            # Second run skips HALog text scan and reuses DIFF_c.json cache while refreshing hbmc tail.
            out2 = dp / "out2"
            rc2 = soc_calib_diff.main([
                "--case", "c",
                "--skip-ring-debug",
                "--skip-ha-debug",
                "--esl-from-diff", str(out1 / "DIFF_c.json"),
                "--moon", str(moon),
                "--esl-logs", str(esl),
                "--out-dir", str(out2),
            ])
            self.assertEqual(rc2, 0)
            diff2 = json.loads((out2 / "DIFF_c.json").read_text(encoding="utf-8"))
            self.assertTrue(diff2["esl_summary"]["ha_from_cache"])
            self.assertEqual(diff2["counter_pair"]["esl_ha_req_logs"], 1)
            self.assertEqual(diff2["routing_channel_check"]["matched"], 1)
            self.assertEqual(diff2["esl_summary"]["text_perf_sums"]["hbmc"]["Total_Read_Cmd"], 42)
            for fname in ("DIFF_c.json", "REPORT_c.md"):
                errs, _ = sanitize_check.audit_file(out2 / fname)
                self.assertEqual(errs, [], f"{fname} failed sanitize: {errs}")

    def test_cfg_audit_l2buf_hash_banners_and_mixed_width_csv(self):
        import cfg_audit
        import sanitize_check
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            (dp / "parameter_AI_bottom").mkdir(parents=True)
            (dp / "parameter_AI_bottom/L2Buf.csv").write_text(
                "######## log ########\n"
                "log_enable,false\n"
                "######## basic ########\n"
                "bank_cnt,8\n"
                "bank_group_cnt,2\n"
                "l2b_clk_frequency,1.8\n"
                "bank_schd_strategy,0 #0: RR\n"
                "l2_compression_enable,false #compression #modify with hha.conf\n"
                "tx_dat_buf_capacity,13 # 12 + 10\n"
                "sub_port_cnt_list,1 2 1 2\n",
                encoding="utf-8",
            )
            repo = Path(__file__).resolve().parents[3]
            out = dp / "out"
            rep = cfg_audit.run_audit(dp, repo, out)
            by_mod = {m["module"]: m for m in rep["modules"]}
            self.assertEqual(by_mod["l2buffer"]["matched_count"], 7)
            self.assertEqual(by_mod["l2buffer"]["diff_count"], 0)
            for fname in ("CONFIG_DIFF.json", "CONFIG_DIFF.md"):
                errs, _ = sanitize_check.audit_file(out / fname)
                self.assertEqual(errs, [], f"{fname} failed sanitize: {errs}")

    def test_soc_calib_diff_bottom_xray_s6a_split_buckets_and_detail(self):
        import soc_calib_diff
        import sanitize_check
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            moon = dp / "moon"
            (moon / "trace").mkdir(parents=True)
            (moon / "statistics_t").write_text(
                "drained 1\nleakedFlits 0\nstimInjected 2\nstimResponses 2\n"
                "sllcFlitsIn_DAT 4\nsllcPldUtil 0.125\n"
                "die0_r18EjectFailures 25\ndie0_r18L1SwapEntries 3\ndie0_r18L1SwapCycles 90\ndie0_r18Injections 400\n"
                "die7_r22EjectFailures 80\ndie7_r22L1SwapEntries 9\ndie7_r22L1SwapCycles 210\ndie7_r22Injections 750\n",
                encoding="utf-8",
            )
            # tx 10: local read (no SLLC); tx 20: remote read (via SLLC)
            (moon / "trace/calib_events.csv").write_text(
                "time_ns,stage,die,mod_id,tx_id,down_id,ch,op,addr,bytes,aux\n"
                "10.00,STIM_INJ,1,0,10,0,req,4,0x90c0000000,256,0\n"
                "15.00,HA_RX,0,5,10,0,req,4,0x90c0000000,256,0\n"
                "40.00,HA_TX,0,5,10,0,dat,1028,0x90c0000000,256,0\n"
                "52.00,DIO3D_RX,0,1,10,0,dat,1028,0x90c0000000,256,1\n"
                "60.00,STIM_DONE,1,0,10,0,dat,1028,0x90c0000000,256,0\n"
                "2500.00,STIM_INJ,1,0,20,0,req,4,0x90c0000200,256,0\n"
                "2510.00,HA_RX,0,5,20,0,req,4,0x90c0000200,256,0\n"
                "2580.00,HA_TX,7,112,20,0,dat,1028,0x90c0000200,256,0\n"
                "2595.00,SLLC_RX,7,0,20,0,dat,1028,0x90c0000200,256,0\n"
                "2615.00,SLLC_TX,0,1,20,0,dat,1028,0x90c0000200,256,12\n"
                "2635.00,DIO3D_RX,0,1,20,0,dat,1028,0x90c0000200,256,1\n"
                "2645.00,STIM_DONE,1,0,20,0,dat,1028,0x90c0000200,256,0\n",
                encoding="utf-8",
            )
            (moon / "sllc_t.csv").write_text(
                "link,port,channel,cycles,flitsIn,flitsOut,datBytes,pldBitsUsed,pldUtil,avgTransitCycles,maxTransitCycles,rxPeak,pipePeak,txPeak\n"
                "sllc3,1,dat,1000,4,4,256,2048,0.125,12.0,15,2,2,2\n",
                encoding="utf-8",
            )
            (moon / "linkload_t.csv").write_text(
                "die,ring,channel,sub,cs,dir,busy,validBusy,validLoad\n"
                "0,18,dat,0,28,1,100,80,0.45\n"
                "1,0,dat,0,1,0,10,5,0.95\n",
                encoding="utf-8",
            )
            out = dp / "out"
            rc = soc_calib_diff.main(["--case", "xray", "--moon-only", str(moon), "--out-dir", str(out)])
            self.assertEqual(rc, 0)
            base = json.loads((out / "MOON_BASELINE.json").read_text(encoding="utf-8"))
            self.assertAlmostEqual(base["stages"]["s6a_local_ns"]["mean"], 12.0)
            self.assertAlmostEqual(base["stages"]["s6a_remote_ns"]["mean"], 55.0)
            self.assertAlmostEqual(base["stages"]["s6a_rem_ha_to_sllc_ns"]["mean"], 15.0)
            self.assertAlmostEqual(base["stages"]["s6a_rem_sllc_transit_ns"]["mean"], 20.0)
            self.assertAlmostEqual(base["stages"]["s6a_rem_sllc_to_3dio_ns"]["mean"], 20.0)
            self.assertEqual(len(base["time_buckets"]), 2)
            self.assertEqual(base["top_slow_has"][0]["die"], 7)
            self.assertEqual(base["top_slow_has"][0]["ha_id"], 112)
            self.assertEqual(base["detail_hotspots"]["top_sllc_dat"][0]["link"], "sllc3")
            self.assertEqual(base["detail_hotspots"]["top_bot_rings"][0]["die"], 0)
            self.assertEqual(base["detail_hotspots"]["top_bot_rings"][0]["ring"], 18)
            self.assertEqual(len(base["top_eject_fail_rings"]), 2)
            self.assertEqual(base["top_eject_fail_rings"][0], {
                "die": 7, "ring": 22, "eject_fail": 80, "l1_swap": 9, "l1_cyc": 210, "inj": 750,
            })
            md_txt = (out / "MOON_BASELINE.md").read_text(encoding="utf-8")
            self.assertIn("## Top 10 Bottom Rings by Eject Failures", md_txt)
            self.assertIn("| 7 | 22 | 80 | 9 | 210 | 750 |", md_txt)
            for fname in ("MOON_BASELINE.json", "MOON_BASELINE.md"):
                errs, _ = sanitize_check.audit_file(out / fname)
                self.assertEqual(errs, [], f"{fname} failed sanitize: {errs}")

    def test_soc_calib_diff_phase3_writes_exit_cycle_hbmc_rank_and_summary(self):
        import soc_calib_diff
        import sanitize_check
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            moon = dp / "moon"
            esl = dp / "esl_logs"
            out = dp / "out"
            (moon / "trace").mkdir(parents=True)
            (esl / "HBMCLog").mkdir(parents=True)
            (esl / "L2Log").mkdir(parents=True)

            (moon / "statistics_w").write_text(
                "simulatedNs 10120.5\ndrained 1\ninFlightAtEnd 0\nleakedFlits 0\n"
                "stimInjected 4\nstimResponses 4\n"
                "cocReadsIn 1\ncocReadsOut 1\ncocWritesIn 3\ncocWritesOut 2\n"
                "haReadsIn 1\nhaWritesIn 2\nhaEvictions 1\nhaDirtyWritebacks 1\n"
                "haL2bRdBytes 256\nhaL2bWrBytes 512\n"
                "haHbmRdReqs 1\nhaHbmWrReqs 2\nhaHbmAct 3\nhaHbmPre 3\nhaHbmRd 8\nhaHbmWr 16\n"
                "haHbmRowHit 18\nhaHbmRowMiss 3\nhaHbmRowConflict 0\n"
                "sllcFlitsIn_DAT 8\nsllcTxBlockedCycles 0\ndio3dTxBlockedCycles 0\n",
                encoding="utf-8",
            )
            (moon / "trace/calib_events.csv").write_text(
                "time_ns,stage,die,mod_id,tx_id,down_id,ch,op,addr,bytes,aux\n"
                "10.00,STIM_INJ,1,0,10,0,req,2,0x90c0000000,256,0\n"
                "20.00,HA_RX,0,5,10,0,req,2,0x90c0000000,256,0\n"
                "80.00,HA_TX,0,5,10,0,rsp,1029,0x90c0000000,256,0\n"
                "95.00,STIM_DONE,1,0,10,0,rsp,1029,0x90c0000000,256,0\n",
                encoding="utf-8",
            )
            stim = dp / "stim_e06.csv"
            stim.write_text(
                "#cycle(ring),node(chip.die.ring.cs),type(0=rd;1=wr),addr,size(B),axiid\n"
                "100,0.1.0.4,0,0x90c0000000,256,1\n"
                "110,0.1.0.4,1,0x90c0000100,256,2\n"
                "120,0.1.0.4,1,0x90c0000200,256,3\n"
                "130,0.1.0.4,1,0x90c0000300,256,4294967295\n",
                encoding="utf-8",
            )
            bank_lines = [f"Bank{i}_FuncPbr : {100 + i}" for i in range(40)]
            (esl / "HBMCLog/HBMC_0.txt").write_text(
                "================================================================================\n"
                "==================== HBMC END ====================\n"
                + "\n".join(bank_lines) + "\n"
                + "Active_cnt : 3 | Read_cnt : 8 | Write_cnt : 16 | Read_with_AP : 1\n"
                + "Row_hit : 18 | Row_miss : 3 | Total_access : 3 | total_ddrc_average_latency : 112.5\n",
                encoding="utf-8",
            )
            (esl / "L2Log/L2_0.txt").write_text(
                "Current Time: 25000\n"
                "Total Rx ha dat cnt: 16\n"
                "Total Tx noc dat cnt: 8\n",
                encoding="utf-8",
            )

            rc = soc_calib_diff.main([
                "--case", "e06",
                "--skip-ring-debug", "--skip-ha-debug",
                "--esl-exit-cycle", "25000",
                "--stim-csv", str(stim),
                "--moon", str(moon),
                "--esl-logs", str(esl),
                "--out-dir", str(out),
            ])
            self.assertEqual(rc, 0)
            diff = json.loads((out / "DIFF_e06.json").read_text(encoding="utf-8"))
            self.assertEqual(diff["timing_pair"]["esl_exit_cycle"], 25000)
            self.assertEqual(diff["timing_pair"]["esl_simulated_ns"], 10000.0)
            self.assertEqual(diff["stim_summary"]["rows"], 4)
            self.assertEqual(diff["stim_summary"]["rd_rows"], 1)
            self.assertEqual(diff["stim_summary"]["wr_rows"], 3)
            self.assertEqual(diff["stim_summary"]["sys_rows"], 1)
            self.assertEqual(diff["moon"]["counters"]["cocWritesIn"], 3)
            self.assertEqual(diff["moon"]["counters"]["cocWritesOut"], 2)
            self.assertEqual(diff["moon"]["counters"]["haDirtyWritebacks"], 1)
            self.assertEqual(diff["moon"]["counters"]["haHbmWrReqs"], 2)
            self.assertEqual(diff["moon"]["counters"]["haHbmAct"], 3)

            rep_md = (out / "REPORT_e06.md").read_text(encoding="utf-8")
            for must_have in ("Active_cnt", "Write_cnt", "Total_access", "total_ddrc_average_latency"):
                self.assertIn(must_have, rep_md)

            rc_sum = soc_calib_diff.main([
                "--case", "phase3",
                "--summarize-dir", str(out),
                "--out-dir", str(out),
            ])
            self.assertEqual(rc_sum, 0)
            sum_md = (out / "SUMMARY_phase3.md").read_text(encoding="utf-8")
            self.assertIn("| e06 |", sum_md)
            self.assertIn("25000 (10000.0)", sum_md)

            # Total_Gbuf_write should be preferred over Write_cnt, and L2 RdLines includes Total_Tx_ha_dat_cnt.
            (esl / "HBMCLog/HBMC_0.txt").write_text(
                "================================================================================\n"
                "==================== HBMC END ====================\n"
                "Active_cnt : 3 | Total_Gbuf_read : 3 | Total_Gbuf_write : 1 | Write_cnt : 8\n",
                encoding="utf-8",
            )
            (esl / "L2Log/L2_0.txt").write_text(
                "Current Time: 25000\n"
                "Total Rx ha dat cnt: 16\n"
                "Total Tx noc dat cnt: 8\n"
                "Total Tx ha dat cnt: 8\n",
                encoding="utf-8",
            )
            self.assertEqual(soc_calib_diff.main([
                "--case", "e06", "--esl-exit-cycle", "25000", "--moon", str(moon), "--esl-logs", str(esl),
                "--out-dir", str(out),
            ]), 0)
            self.assertEqual(soc_calib_diff.main([
                "--case", "phase3", "--summarize-dir", str(out), "--out-dir", str(out),
            ]), 0)
            sum_md2 = (out / "SUMMARY_phase3.md").read_text(encoding="utf-8")
            self.assertIn("| 2.0 vs 2.0 | 1.0 vs 2.0 | 1/2 vs 3/1 |", sum_md2)

            for fname in ("DIFF_e06.json", "REPORT_e06.md", "SUMMARY_phase3.md"):
                errs, _ = sanitize_check.audit_file(out / fname)
                self.assertEqual(errs, [], f"{fname} failed sanitize: {errs}")

    def test_phase3_negative_write_and_hbm_latency_regression(self):
        import soc_calib_diff
        with tempfile.TemporaryDirectory() as d:
            dp = Path(d)
            ref = {
                "counters": {"haHbmRdReqs": 100, "haHbmWrReqs": 100, "haEvictions": 20},
                "stages": {
                    "e2e_ns": {"count": 100, "mean": 200.0, "p95": 350.0},
                    "s5_ha_mem_ns": {"count": 100, "mean": 120.0, "p95": 240.0},
                },
                "routing": {},
            }
            ext = {
                "counters": {"haHbmRdReqs": 100, "haHbmWrReqs": 100, "haEvictions": 20},
                "stages": {
                    "e2e_ns": {"count": 100, "mean": 205.0, "p95": 355.0},
                    "s5_ha_mem_ns": {"count": 100, "mean": 150.0, "p95": 290.0},
                },
                "routing": {},
            }
            (dp / "ref.json").write_text(json.dumps(ref), encoding="utf-8")
            (dp / "ext.json").write_text(json.dumps(ext), encoding="utf-8")
            rc = soc_calib_diff.main([
                "--case", "neg_p3",
                "--ref-summary", str(dp / "ref.json"),
                "--ext-summary", str(dp / "ext.json"),
                "--tol-pct", "5.0",
                "--out-dir", str(dp / "out"),
            ])
            self.assertEqual(rc, 1)
            diff = json.loads((dp / "out/DIFF_neg_p3.json").read_text(encoding="utf-8"))
            self.assertFalse(diff["passed"])
            self.assertEqual(diff["first_divergent_stage"], "s5_ha_mem_ns")


if __name__ == "__main__":
    unittest.main()

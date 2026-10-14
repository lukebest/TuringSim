"""Fixed-block placement contract tests (stdlib only; no simulator or WG runs).

Run from anywhere: python integration/core_level/tests/mapping/test_placement.py
"""

from copy import deepcopy
from itertools import permutations
import json
from pathlib import Path
import random
import subprocess
import sys
import tempfile
import unittest

CORE = Path(__file__).resolve().parents[2]
ROOT = CORE.parents[1]
sys.path.insert(0, str(CORE))
sys.path.insert(0, str(CORE / "tests" / "mapper"))
import mapping_optimizer  # noqa: E402
from placement import (unique_json_object, validate_layout, validate_mapping,
                       validate_positions)  # noqa: E402
from graph_check import check_graph, derive_convention  # noqa: E402


def independent_positions(layout, block_order=None, local_orders=None):
    """Construct a placement without any production position helpers."""
    count, _, node_cols, core_rows, core_cols = layout
    cpp = core_rows * core_cols
    blocks = list(range(count)) if block_order is None else block_order
    local = [list(range(cpp)) for _ in range(count)] if local_orders is None else local_orders
    return {node * cpp + unit: ((blocks[node] % node_cols) * core_cols + cell % core_cols,
                               (blocks[node] // node_cols) * core_rows + cell // core_cols)
            for node in range(count) for unit, cell in enumerate(local[node])}


class PlacementTests(unittest.TestCase):
    LAYOUT = (4, 2, 2, 2, 3)

    def setUp(self):
        self.positions = independent_positions(self.LAYOUT)

    def test_identity_and_degenerate_grids(self):
        for layout in ((1, 1, 1, 1, 1), (1, 1, 1, 2, 3), (3, 1, 3, 1, 1),
                       (3, 3, 1, 2, 1), (2, 1, 2, 1, 3), (56, 7, 8, 6, 6)):
            with self.subTest(layout=layout):
                positions = independent_positions(layout)
                self.assertEqual(validate_positions(positions, *layout), positions)

    def test_block_exchanges_and_free_internal_permutations(self):
        local = [[5, 0, 4, 1, 3, 2], [2, 5, 1, 4, 0, 3],
                 [4, 1, 5, 0, 2, 3], [3, 2, 0, 5, 1, 4]]
        for blocks, orders in (([3, 1, 0, 2], None), (None, local), ([3, 1, 0, 2], local)):
            with self.subTest(blocks=blocks, orders=orders):
                positions = independent_positions(self.LAYOUT, blocks, orders)
                self.assertEqual(validate_positions(positions, *self.LAYOUT), positions)
                # The optimizer imports the same validator; non-identity is accepted there too.
                self.assertEqual(mapping_optimizer.validate_positions(positions, *self.LAYOUT), positions)

    def test_json_ids_normalize_without_mutating_input(self):
        raw = {str(unit): list(xy) for unit, xy in reversed(list(self.positions.items()))}
        before = deepcopy(raw)
        self.assertEqual(validate_positions(raw, *self.LAYOUT), self.positions)
        self.assertEqual(raw, before)
        self.assertEqual(list(validate_positions(raw, *self.LAYOUT)), list(range(24)))

    def test_exhaustive_tiny_grid_accepts_exactly_block_preserving_mappings(self):
        layout = (2, 1, 2, 1, 2)
        accepted = []
        for cells in permutations([(0, 0), (1, 0), (2, 0), (3, 0)]):
            positions = dict(enumerate(cells))
            expected = ({cells[0][0], cells[1][0]} in ({0, 1}, {2, 3}))
            try:
                validate_positions(positions, *layout)
                valid = True
                accepted.append(positions)
            except ValueError:
                valid = False
            self.assertEqual(valid, expected, positions)
        self.assertEqual(len(accepted), 8)  # 2 block orders * 2! core orders per node

    def test_seeded_rectangular_permutations(self):
        rng = random.Random(42)
        for _ in range(40):
            blocks = rng.sample(range(4), 4)
            orders = [rng.sample(range(6), 6) for _ in range(4)]
            positions = independent_positions(self.LAYOUT, blocks, orders)
            self.assertEqual(validate_positions(positions, *self.LAYOUT), positions)

    def test_reject_partial_cross_node_swap(self):
        self.positions[0], self.positions[6] = self.positions[6], self.positions[0]
        with self.assertRaisesRegex(ValueError, "one complete aligned"):
            validate_positions(self.positions, *self.LAYOUT)

    def test_reject_scattered_nodes(self):
        # Interleave two owners while preserving all IDs/cells and grid dimensions.
        for unit in (0, 2, 4):
            self.positions[unit], self.positions[unit + 6] = self.positions[unit + 6], self.positions[unit]
        with self.assertRaisesRegex(ValueError, "one complete aligned"):
            validate_positions(self.positions, *self.LAYOUT)

    def test_reject_unaligned_rectangles(self):
        positions = {unit: ((x + 1) % 6, y) for unit, (x, y) in self.positions.items()}
        with self.assertRaisesRegex(ValueError, "one complete aligned"):
            validate_positions(positions, *self.LAYOUT)

    def test_reject_duplicate_cells(self):
        self.positions[1] = self.positions[0]
        with self.assertRaisesRegex(ValueError, "bijection"):
            validate_positions(self.positions, *self.LAYOUT)

    def test_reject_missing_or_extra_ids(self):
        for replacement in (None, -1, 24):
            positions = dict(self.positions)
            cell = positions.pop(0)
            if replacement is not None:
                positions[replacement] = cell
            with self.subTest(replacement=replacement), self.assertRaisesRegex(ValueError, "exactly unit IDs"):
                validate_positions(positions, *self.LAYOUT)

    def test_reject_invalid_id_spellings_and_types(self):
        for key in ("00", "+0", " 0", "0.0", "x", False, 0.0):
            positions = dict(self.positions)
            positions[key] = positions.pop(0)
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "invalid unit ID"):
                validate_positions(positions, *self.LAYOUT)

    def test_reject_integer_and_string_aliases(self):
        self.positions["0"] = self.positions[0]
        with self.assertRaisesRegex(ValueError, "duplicate unit ID"):
            validate_positions(self.positions, *self.LAYOUT)

    def test_reject_noninteger_coordinates(self):
        for value in (0.5, 0.0, "0", False, None, float("inf"), float("nan")):
            for axis in (0, 1):
                positions = dict(self.positions)
                xy = [0, 0]
                xy[axis] = value
                positions[0] = xy
                with self.subTest(value=value, axis=axis), self.assertRaisesRegex(ValueError, "integers"):
                    validate_positions(positions, *self.LAYOUT)

    def test_reject_out_of_bounds_coordinates(self):
        for xy in ((-1, 0), (0, -1), (6, 0), (0, 4)):
            positions = dict(self.positions)
            positions[0] = xy
            with self.subTest(xy=xy), self.assertRaisesRegex(ValueError, "out of bounds"):
                validate_positions(positions, *self.LAYOUT)

    def test_reject_malformed_positions(self):
        for xy in (None, [], [0], [0, 0, 0], "00", {"x": 0, "y": 0}):
            positions = dict(self.positions)
            positions[0] = xy
            with self.subTest(xy=xy), self.assertRaisesRegex(ValueError, "exactly"):
                validate_positions(positions, *self.LAYOUT)
        for positions in (None, [], "bad"):
            with self.subTest(positions=positions), self.assertRaisesRegex(ValueError, "object"):
                validate_positions(positions, *self.LAYOUT)

    def test_reject_invalid_dimensions(self):
        for index in range(5):
            for value in (0, -1, True, 1.0, "2", None):
                layout = list(self.LAYOUT)
                layout[index] = value
                with self.subTest(index=index, value=value), self.assertRaisesRegex(ValueError, "positive integer"):
                    validate_positions(self.positions, *layout)
        with self.assertRaisesRegex(ValueError, "node_grid"):
            validate_layout(5, 2, 2, 2, 3)

    def test_metadata_matches_authoritative_config(self):
        data = {"positions": self.positions, "num_units": 24, "num_nodes": 4,
                "cores_per_node": 6, "grid": {"rows": 4, "cols": 6},
                "node_grid": [2, 2], "core_grid": [2, 3]}
        self.assertEqual(validate_mapping(data, *self.LAYOUT), self.positions)
        self.assertEqual(validate_mapping({"positions": self.positions}, *self.LAYOUT), self.positions)
        for field, value in (("num_units", 25), ("num_nodes", 6), ("cores_per_node", 4),
                             ("num_units", 24.0), ("num_nodes", True),
                             ("grid", {"rows": 6, "cols": 4}), ("grid", {"rows": "4"}),
                             ("grid", {"cols": 6.0}), ("grid", []),
                             ("node_grid", [1, 4]), ("core_grid", [3, 2]),
                             ("core_grid", [2.0, 3]), ("core_grid", None)):
            broken = dict(data)
            broken[field] = value
            with self.subTest(field=field, value=value), self.assertRaisesRegex(ValueError, field):
                validate_mapping(broken, *self.LAYOUT)
        for broken in ([], None, {}):
            with self.subTest(broken=broken), self.assertRaises(ValueError):
                validate_mapping(broken, *self.LAYOUT)

    def test_reject_duplicate_json_keys(self):
        for text in ('{"positions":{"0":[0,0],"0":[1,0]}}',
                     '{"positions":{},"positions":{}}', '{"grid":{"rows":4,"rows":4}}'):
            with self.subTest(text=text), self.assertRaisesRegex(ValueError, "duplicate JSON key"):
                json.loads(text, object_pairs_hook=unique_json_object)


class MapperContractTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="core_placement_")
        self.addCleanup(self.temp.cleanup)
        self.work = Path(self.temp.name)

    def run_mapper(self, layout, mapping_text=None):
        count, rows, cols, core_rows, core_cols = layout
        config = self.work / "system.json"
        config.write_text(json.dumps({"decode": {"num_nodes": count, "node_grid": [rows, cols],
                                                "core_grid": [core_rows, core_cols]}}), encoding="utf-8")
        out = self.work / "graphs" / "Cores"
        command = [sys.executable, str(CORE / "topology_mapper.py"),
                   "--system_config", str(config), "--out", str(out)]
        if mapping_text is not None:
            mapping = self.work / "mapping.json"
            mapping.write_text(mapping_text, encoding="utf-8")
            command += ["--mapping", str(mapping)]
        result = subprocess.run(command, capture_output=True, text=True, timeout=20)
        return result, out

    def test_mapper_accepts_remapping_and_preserves_physical_mesh(self):
        conv = derive_convention(ROOT / "noc-simulator" / "data" / "Mesh4x4")
        for layout in ((1, 1, 1, 1, 1), (1, 1, 1, 2, 3), (2, 1, 2, 1, 3),
                       (3, 3, 1, 1, 1), (4, 2, 2, 2, 3)):
            count, _, _, cr, cc = layout
            positions = independent_positions(layout, list(reversed(range(count))),
                                              [list(reversed(range(cr * cc))) for _ in range(count)])
            result, out = self.run_mapper(layout, json.dumps({"positions": positions}))
            with self.subTest(layout=layout):
                self.assertEqual(result.returncode, 0, result.stderr)
                total, links = check_graph(out, *layout, "MeshCore", conv, positions=positions)
                _, rows, cols = validate_layout(*layout)
                self.assertEqual(total, count * cr * cc)
                self.assertEqual(links, rows * (cols - 1) + cols * (rows - 1))

    def test_mapper_rejects_bad_mapping_before_writing(self):
        layout = (2, 1, 2, 1, 2)
        valid = independent_positions(layout)
        mixed = dict(valid)
        mixed[0], mixed[2] = mixed[2], mixed[0]
        fractional = dict(valid)
        fractional[0] = [0.5, 0]
        missing = dict(valid)
        missing.pop(0)
        duplicate = dict(valid)
        duplicate[1] = duplicate[0]
        for text, message in ((json.dumps({"positions": mixed}), "one complete aligned"),
                              (json.dumps({"positions": fractional}), "integers"),
                              (json.dumps({"positions": missing}), "exactly unit IDs"),
                              (json.dumps({"positions": duplicate}), "bijection"),
                              (json.dumps({"positions": valid, "grid": {"rows": 2, "cols": 2}}), "grid"),
                              ('{"positions":{"0":[0,0],"0":[1,0]}}', "duplicate JSON key"),
                              ('{"positions":', "invalid mapping"), ("[]", "JSON object"),
                              ('{"positions":{"00":[0,0]}}', "invalid unit ID")):
            with self.subTest(message=message):
                result, out = self.run_mapper(layout, text)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(message, result.stderr)
                self.assertNotIn("Traceback", result.stderr)
                self.assertFalse(out.parent.exists(), "invalid mapping must not create output directories")

    def test_invalid_mapping_preserves_existing_graph(self):
        layout = (2, 1, 2, 1, 2)
        out = self.work / "graphs" / "Cores"
        out.parent.mkdir()
        out.write_bytes(b"previous valid graph\n")
        result, _ = self.run_mapper(layout, '{"positions":{}}')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(out.read_bytes(), b"previous valid graph\n")

    def test_mapper_and_optimizer_reject_nonpositive_dimensions(self):
        for layout in ((1, 1, 1, 0, 2), (1, 1, 1, -2, -3), (1, True, 1, 1, 1)):
            with self.subTest(layout=layout):
                result, out = self.run_mapper(layout)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("positive integer", result.stderr)
                self.assertFalse(out.exists())
                opt = self.work / "optimizer" / "mapping.json"
                result = subprocess.run([sys.executable, str(CORE / "mapping_optimizer.py"),
                                         "--identity",
                                         "--system_config", str(self.work / "system.json"),
                                         "--out", str(opt)], capture_output=True, text=True, timeout=20)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("positive integer", result.stderr)
                self.assertFalse(opt.parent.exists())


if __name__ == "__main__":
    unittest.main(verbosity=2)

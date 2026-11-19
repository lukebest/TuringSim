"""Fixed 56-node geometry for reference mapper, identity and protocol tests."""
import json
from pathlib import Path


def write_reference_system(path):
    doc = {phase: {"num_nodes": 56, "node_grid": [7, 8], "core_grid": [6, 6],
                   "n_redundant_shared_exp": 4} for phase in ("prefill", "decode")}
    Path(path).write_text(json.dumps(doc))
    return doc

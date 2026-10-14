"""Small, content-addressed manifests for core mapping and graph reuse."""
import hashlib
import json
from pathlib import Path

from placement import unique_json_object


def load_json(path):
    return json.loads(Path(path).read_text(encoding="utf-8"),
                      object_pairs_hook=unique_json_object)


def digest(data):
    raw = json.dumps(data, sort_keys=True, separators=(",", ":"),
                     allow_nan=False).encode()
    return hashlib.sha256(raw).hexdigest()


def file_digest(path):
    h = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(4 * 1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def source_digest(names):
    here = Path(__file__).resolve().parent
    return digest({name: file_digest(here / name) for name in names})


def seal(document):
    return {**document, "integrity": digest(document)}


def verify(document):
    body = {key: value for key, value in document.items() if key != "integrity"}
    if document.get("integrity") != digest(body):
        raise ValueError("artifact integrity mismatch; regenerate it")


OPTIMIZER_SOURCES = (
    "mapping_optimizer.py", "mapping_artifacts.py", "mapping_profiles.py",
    "core_search.py", "node_initialization.py", "traffic.py", "placement.py",
    "unit_mapping.py", "../node_level/mapping_optimizer.py",
)


def request_manifest(profiles, params, mode, identity=False):
    return {
        "schema": 1, "kind": "identity" if identity else "hierarchical",
        "params": params, "traffic_mode": mode,
        "profiles": [{"dag_sha256": file_digest(dag) if dag else None,
                      "system_sha256": file_digest(system), "section": section}
                     for dag, system, section in profiles],
        "optimizer_sha256": source_digest(OPTIMIZER_SOURCES),
    }


def graph_manifest(system, section, mapping):
    return {
        "schema": 1, "system_sha256": file_digest(system), "section": section,
        "mapping_sha256": file_digest(mapping) if mapping else None,
        "mapper_sha256": source_digest(("topology_mapper.py", "placement.py",
                                         "unit_mapping.py", "mapping_artifacts.py")),
    }

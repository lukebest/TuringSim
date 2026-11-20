"""Configuration and real wrapper optimize/map stage integration."""
import json
from pathlib import Path
import sys

import pytest

WRAPPER = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(WRAPPER))
import run


def config(tmp_path, settings="", level="core_level"):
    text = (Path(__file__).parent / "fixtures" / "ref_node_small.toml").read_text()
    text = text.replace('level = "node_level"', f'level = "{level}"')
    text = text.replace("[mapping_opt]", "[mapping_opt]\n" + settings)
    path = tmp_path / "config.toml"
    path.write_text(text)
    return path


def test_core_defaults(tmp_path):
    p = run.load_and_validate(config(tmp_path))
    assert p["mapping_params"]["core_rounds"] == 10
    assert p["mapping_params"]["core_swaps_per_node"] == 1000
    assert p["mapping_traffic_mode"] == "packet_weighted"
    assert p["mapping_profiles"] == []


@pytest.mark.parametrize("settings", [
    "core_rounds = -1", "core_rounds = true", "core_swaps_per_node = 0",
    "core_swaps_per_node = 1.5", 'traffic_mode = "bytes"', 'profiles = "bad"',
    'profiles = [{dag="a", system_config="b", section="oops"}]',
])
def test_bad_core_settings(tmp_path, settings):
    with pytest.raises(run.ConfigError):
        run.load_and_validate(config(tmp_path, settings))


def test_zero_rounds_and_profile_paths(tmp_path):
    p = run.load_and_validate(config(tmp_path,
        'core_rounds=0\ntraffic_mode="equal_workload"\n'
        'profiles=[{dag="another.dag", system_config="system.json", section="decode"}]'))
    assert p["mapping_params"]["core_rounds"] == 0
    assert p["mapping_profiles"][0]["dag"] == WRAPPER / "another.dag"


def test_profiles_rejected_at_node_level(tmp_path):
    with pytest.raises(run.ConfigError, match="only at core level"):
        run.load_and_validate(config(tmp_path, 'traffic_mode="equal_workload"', "node_level"))


@pytest.mark.parametrize("key,value", [("se_weight", "2"), ("compact_factor", "nan"),
                                       ("compact_factor", "inf")])
def test_objective_and_finite_controls(tmp_path, key, value):
    path = config(tmp_path)
    text = path.read_text()
    import re
    path.write_text(re.sub(rf"^{key}\s*=.*$", f"{key}={value}", text, flags=re.M))
    with pytest.raises(run.ConfigError):
        run.load_and_validate(path)


@pytest.fixture
def plan(tmp_path, monkeypatch):
    monkeypatch.setattr(run, "WRAPPER", tmp_path)
    monkeypatch.setattr(run, "REPO", tmp_path)
    level = tmp_path / "run" / "case" / "core_level"
    (level / "adapter").mkdir(parents=True)
    (level / "wse_wg" / "in").mkdir(parents=True)
    dag = level / "adapter" / "tiny.dag"
    dag.write_text("OP a COMM 0 3\nOP b COMM 0 3\n")
    system = level / "wse_wg" / "in" / "system.json"
    system.write_text(json.dumps({"decode": {"num_nodes": 1, "node_grid": [1, 1],
                                             "core_grid": [2, 2]}}))
    sibling = level.parent / "node_level"
    sibling.mkdir()
    (sibling / "keep").write_text("unchanged")
    return {"level": "core_level", "mapping_enabled": True, "skip_mapping": False,
            "mapping_params": {"beam": 4, "top_k": 2,
                "sa_iters": 20, "compact_factor": 1.2, "se_weight": 1, "seed": 42,
                "core_rounds": 2, "core_swaps_per_node": 10},
            "mapping_path": level / "map_opt" / "mapping.json", "dag_path": dag,
            "system_json": system, "iter_phase": "decode", "graph_name": "Cores4",
            "graph_path": tmp_path / "noc-simulator" / "data" / "Cores4",
            "mapping_csv": level / "mapper" / "mapping.csv", "num_nodes": 1, "grid": [1, 1]}


def test_real_wrapper_stages_reuse_isolation_and_staleness(plan):
    run.stage_optimize(plan)
    run.stage_map(plan)
    doc = json.loads(plan["mapping_path"].read_text())
    assert doc["search"]["cost_final"] < doc["search"]["cost_identity"]
    assert (plan["mapping_path"].parents[1].parent / "node_level" / "keep").read_text() == "unchanged"
    before = plan["mapping_path"].read_bytes(), plan["mapping_csv"].read_bytes()
    plan.update(skip_mapping=True)
    run.stage_optimize(plan)
    run.stage_map(plan)
    assert before == (plan["mapping_path"].read_bytes(), plan["mapping_csv"].read_bytes())
    plan["dag_path"].write_text("OP a COMM 0 2\n")
    with pytest.raises(run.StageError, match="core mapping failed"):
        run.stage_optimize(plan)


def test_disabled_mapping_writes_the_identity_placement(plan):
    identity = "logical,physical\n0,0\n1,1\n2,2\n3,3\n"  # one node of 2x2 cores
    run.stage_optimize(plan)
    run.stage_map(plan)
    assert plan["mapping_csv"].read_text() != identity
    plan.update(mapping_enabled=False)
    run.stage_optimize(plan)
    run.stage_map(plan)
    assert plan["mapping_csv"].read_text() == identity


def test_node_optimizer_arguments_unchanged(plan, monkeypatch):
    calls = []
    def fake_run(cmd, **kwargs):
        calls.append(cmd)
        class Result:
            returncode = 0
            stdout = stderr = ""
        return Result()
    monkeypatch.setattr(run.subprocess, "run", fake_run)
    plan["level"] = "node_level"
    run.stage_optimize(plan)
    assert calls[0][1] == str(run.INTEGRATION / "mapping_optimizer.py")
    assert "--core_rounds" not in calls[0] and "--traffic_mode" not in calls[0]

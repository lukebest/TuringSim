from pathlib import Path
import sys

import pytest

WRAPPER_DIR = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(WRAPPER_DIR))
from run import ConfigError, load_and_validate  # noqa: E402

REF_CONFIG = Path(__file__).parent / "fixtures" / "ref_node_small.toml"


def test_mapping_opt_section_controls_optimizer(tmp_path):
    config = tmp_path / "mapping_opt.toml"
    config.write_text(REF_CONFIG.read_text().replace(
        "[mapping_opt]\nenabled = true\nbeam = 32",
        "[mapping_opt]\nenabled = false\nbeam = 17"))

    plan = load_and_validate(config)
    assert plan["mapping_enabled"] is False
    assert plan["mapping_params"]["beam"] == 17


def test_old_mapping_section_is_rejected(tmp_path):
    config = tmp_path / "old_mapping.toml"
    config.write_text(REF_CONFIG.read_text().replace("[mapping_opt]", "[mapping]"))

    with pytest.raises(ConfigError, match=r"\[mapping\] was renamed to \[mapping_opt\]"):
        load_and_validate(config)

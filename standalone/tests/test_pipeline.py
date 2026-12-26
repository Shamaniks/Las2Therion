import copy

import numpy as np
import pytest

from conftest import S, write_las
from las2therion import Las2TherionError
from las2therion_standalone import config, pipeline


@pytest.mark.parametrize("cumulative, stations", [(False, 2), (True, 3)])
def test_both_step_modes_and_output_path(scene, tmp_path, cumulative, stations):
    scene["therion"]["cumulative_step"] = cumulative
    output = tmp_path / "new folder" / "my name.th"
    stats = pipeline.run_pipeline(scene, str(output), log=lambda line: None)
    assert stats["stations"] == stations
    assert output.read_text("utf-8").startswith("survey cave\n")


def test_step_mode_defaults_to_straight_line(scene, tmp_path):
    stats = pipeline.run_pipeline(scene, str(tmp_path / "a.th"), log=lambda line: None)
    assert stats["stations"] == 2


def test_default_output_and_relative_inputs(scene, tmp_path, monkeypatch):
    monkeypatch.setattr(config, "base_dir", lambda: str(tmp_path))
    scene["ingestion"] = {"cloud_path": "cloud.laz", "track_path": "track.las"}
    pipeline.run_pipeline(scene, log=lambda line: None)
    assert (tmp_path / "therion_files" / "cave.th").is_file()


@pytest.mark.parametrize(
    "section, key, value, message",
    [
        ("ingestion", "cloud_path", None, "No measurement cloud"),
        ("ingestion", "track_path", "missing.laz", "not found"),
        ("ingestion", "mode", "chunks", "not supported"),
        ("therion", "step_meters", 0, "greater than zero"),
        ("therion", "survey_name", "a b", "Survey name"),
        ("downsampling", "voxel_size", "x", "must be a number"),
    ],
)
def test_bad_input(scene, tmp_path, section, key, value, message):
    cfg = copy.deepcopy(scene)
    cfg.setdefault(section, {})[key] = value
    with pytest.raises(config.ConfigError, match=message):
        pipeline.run_pipeline(cfg, str(tmp_path / "a.th"), log=lambda line: None)


def test_input_is_never_overwritten(scene):
    with pytest.raises(config.ConfigError, match="input"):
        pipeline.run_pipeline(scene, scene["ingestion"]["track_path"], log=lambda line: None)


def test_no_time_overlap(scene, tmp_path):
    scene["ingestion"]["cloud_path"] = write_las(tmp_path / "late.las", [[1, 1, 1]], [9999 * S])
    with pytest.raises(Las2TherionError, match="overlap"):
        pipeline.run_pipeline(scene, str(tmp_path / "a.th"), log=lambda line: None)


def test_command_line(scene, tmp_path, capsys):
    path = str(tmp_path / "c.yaml")
    config.save(path, scene)
    assert pipeline.main(["--config", path, "--output", str(tmp_path / "a.th")]) == 0
    assert pipeline.main(["--config", path, "--cloud", "nope.laz"]) == 1
    assert "ERROR" in capsys.readouterr().out


def test_parameters_have_no_input_paths(tmp_path):
    cfg = config.merge(config.DEFAULTS, {"ingestion": {"cloud_path": "c", "session_dir": "d"},
                                         "normals": {"knn": 15}})
    parameters = config.without_inputs(cfg)
    assert parameters["ingestion"] == {"mode": "single_file"}
    assert parameters["normals"] == {"knn": 15}  # unused keys are preserved
    assert cfg["ingestion"]["cloud_path"] == "c"


def test_failed_save_keeps_the_old_file(tmp_path):
    path = tmp_path / "c.yaml"
    config.save(str(path), {"a": 1})
    with pytest.raises(config.ConfigError):
        config.save(str(path), {"a": object()})
    assert config.load(str(path)) == {"a": 1}
    assert not (tmp_path / "c.yaml.tmp").exists()


def test_reading_in_blocks_and_truncated_file(tmp_path, monkeypatch):
    monkeypatch.setattr(pipeline, "READ_BLOCK", 3)
    xyz = np.arange(30.0).reshape(10, 3)
    path = write_las(tmp_path / "a.las", xyz, np.arange(10.0))
    read, time = pipeline.read_las(path, "Trajectory")
    assert np.allclose(read - [500000, 4000000, 100], xyz) and time.tolist() == list(range(10))
    with open(path, "r+b") as stream:
        stream.truncate(stream.seek(0, 2) - 56)  # two point records of format 1
    with pytest.raises(config.ConfigError):
        pipeline.read_las(path, "Trajectory")

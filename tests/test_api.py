"""pytest tests for the array API.  Run:  PYTHONPATH=python pytest tests"""
import re

import numpy as np
import pytest

from las2therion.api import Cancelled, Las2TherionError, build_survey, legacy_seconds
from las2therion.therion import sort_walls

S = 1_000_000_000.0  # one second in nanoseconds


def scene():
    """Straight 12 m corridor walked along +Y, one second per metre.
    The trajectory is already thinned: stations at 0, 5, 10 and 12 m."""
    y = np.arange(0, 12.5, 0.5)
    stations = np.array([0.0, 5.0, 10.0, 12.0])
    track = np.c_[0 * stations, stations, 0 * stations]
    t = (100 + y) * S
    cloud = np.r_[np.c_[2 + 0 * y, y, 0 * y], np.c_[-3 + 0 * y, y, 1 + 0 * y]]
    return cloud, np.r_[t, t], track, (100 + stations) * S


def build(tmp_path, data=None, **changes):
    args = dict(survey_name="t", output_path=str(tmp_path / "sub" / "t.th"))
    args.update(changes)
    return build_survey(*(data or scene()), **args)


def test_end_to_end(tmp_path):
    stats = build(tmp_path)
    assert (stats["stations"], stats["legs"]) == (4, 3)  # every trajectory point is a station
    assert stats["wall_shots"] > 0 and stats["cloud_points"] == 50
    text = (tmp_path / "sub" / "t.th").read_text("utf-8")
    assert text.startswith("survey t\n") and text.rstrip().endswith("endsurvey")
    assert text.count("centerline") == 2 * text.count("endcenterline")
    assert re.search(r"^    0     1     5\.00 0\.0 \+0\.0$", text, re.M)


def test_legacy_time_rounding():
    assert legacy_seconds(np.array([0.49 * S, 0.5 * S, 1.5 * S, np.nan])).tolist() == [0, 0, 2, 0]


def test_points_before_trajectory_are_ignored(tmp_path):
    cloud, ct, track, tt = scene()
    ct = ct.copy()
    ct[0] = 1 * S
    stats = build(tmp_path, (cloud, ct, track, tt))
    assert stats["cloud_points_before_trajectory"] == 1 and stats["warnings"]


@pytest.mark.parametrize("changes", [{"survey_name": "a b"}, {"survey_name": "-a"}, {"output_path": ""}])
def test_bad_parameters(tmp_path, changes):
    with pytest.raises(Las2TherionError):
        build(tmp_path, **changes)


def test_bad_data(tmp_path):
    cloud, ct, track, tt = scene()
    for data in ((cloud[:0], ct[:0], track, tt), (cloud, ct, track[:1], tt[:1]),
                 (cloud, ct + 1000 * S, track, tt), (cloud, ct, track, tt[::-1]),
                 (cloud * np.nan, ct, track, tt)):
        with pytest.raises(Las2TherionError):
            build(tmp_path, data)


def test_cancel(tmp_path):
    with pytest.raises(Cancelled):
        build(tmp_path, progress=lambda stage, done, total: stage != "Generating wall shots")


def test_empty_wall_sector():
    assert sort_walls(np.array([[1.0, 0.0, 90.0]]), 16, 8).shape == (0, 3)

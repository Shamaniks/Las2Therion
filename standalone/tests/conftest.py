import sys
from pathlib import Path

import laspy
import numpy as np
import pytest

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "standalone"), str(ROOT / "python")]

S = 1_000_000_000.0  # one second in nanoseconds


def write_las(path, xyz, time):
    header = laspy.LasHeader(point_format=1, version="1.2")
    header.scales = [0.001] * 3
    header.offsets = [500000, 4000000, 100]
    las = laspy.LasData(header)
    las.x, las.y, las.z = (np.asarray(xyz) + header.offsets).T
    las.gps_time = time
    las.write(str(path))
    return str(path)


@pytest.fixture
def scene(tmp_path):
    """A zigzag trajectory on which the two step modes differ, with a cloud around it."""
    track = np.array([[0, 0, 0], [0, 3, 0], [0, 0, 0], [0, 3, 0], [0, 6, 0]], float)
    times = (100 + np.arange(5.0)) * S
    cloud = np.r_[track + [2, 0, 0], track + [-2, 0, 1]]
    return {
        "ingestion": {
            "cloud_path": write_las(tmp_path / "cloud.laz", cloud, np.r_[times, times]),
            "track_path": write_las(tmp_path / "track.las", track, times),
        },
        "therion": {"step_meters": 5.0, "survey_name": "cave"},
    }

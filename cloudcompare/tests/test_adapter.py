"""The entry points the C++ plugin imports."""
import json
from array import array

import pytest

from las2therion_cloudcompare import bridge, selftest


def test_raw_buffers(tmp_path):
    track = array("d", [0, 0, 0, 0, 1, 0])
    cloud = array("d", [1, 0, 0, 1, 1, 0])
    time = array("d", [100e9, 101e9])
    stats = bridge.run(cloud, time, track, time, "t", str(tmp_path / "t.th"), None)
    assert json.loads(stats)["legs"] == 1


def test_selftest():
    assert "NumPy" in selftest.run()
    assert "SciPy" in selftest.check_environment()


@pytest.mark.parametrize("method, kept", [("voxel", 2), ("cumulative_step", 3), ("direct_step", 2)])
def test_subsample(method, kept):
    # x = 0, 3, 0, 3, 6: the three methods can be told apart.
    xyz = array("d", [0, 0, 0, 3, 0, 0, 0, 0, 0, 3, 0, 0, 6, 0, 0])
    size = 4 if method == "voxel" else 5
    assert len(bridge.subsample(xyz, method, size)) == 4 * kept


def test_unknown_method():
    with pytest.raises(ValueError):
        bridge.subsample(array("d", [0, 0, 0]), "centroid", 1)

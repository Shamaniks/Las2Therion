"""The entry points the C++ plugin imports."""
import json
from array import array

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

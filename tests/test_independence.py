"""The backend must import and run without CloudCompare, a GUI or the plugin glue."""
import os
import subprocess
import sys
from pathlib import Path

import las2therion

SCRIPT = """
import sys

BLOCKED = {"pycc", "cccorelib", "tkinter", "PyQt5", "PyQt6", "PySide6", "las2therion_cloudcompare"}

class Block:
    def find_spec(self, name, path=None, target=None):
        if name.split(".")[0] in BLOCKED:
            raise ImportError("the backend must not import " + name)

sys.meta_path.insert(0, Block())
import numpy as np
from las2therion import build_survey, step_subsample, voxel_subsample

y = np.arange(5.0)
track = np.c_[0 * y, y, 0 * y]
t = (100 + y) * 1e9
assert build_survey(track + [1, 0, 0], t, track, t, survey_name="t", output_path="t.th")["legs"] == 4
assert step_subsample(track, 2).tolist() == [0, 2, 4]
assert len(voxel_subsample(track, 2)) == 3
"""


def test_backend_runs_alone(tmp_path):
    root = Path(las2therion.__file__).resolve().parents[1]  # source tree or site-packages
    env = dict(os.environ, PYTHONPATH=str(root), PYTHONDONTWRITEBYTECODE="1")
    subprocess.run([sys.executable, "-c", SCRIPT], cwd=tmp_path, env=env, check=True)

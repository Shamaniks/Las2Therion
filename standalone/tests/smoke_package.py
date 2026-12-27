"""Check a built application with generated LAS/LAZ files.

usage: python standalone/tests/smoke_package.py dist/las2therion
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np

from conftest import S, write_las

app = Path(sys.argv[1]).resolve()
exe = app / ("las2therion.exe" if os.name == "nt" else "las2therion")
for required in (exe, app / "config.yaml", app / "LICENSE"):
    assert required.is_file(), f"missing: {required}"

# The application must not find anything through the build environment.
env = {k: v for k, v in os.environ.items() if not k.upper().startswith(("PYTHON", "VIRTUAL_ENV"))}


def run(*args):
    return subprocess.run([str(exe), *args], env=env, cwd=tempfile.gettempdir(), timeout=300).returncode


assert run("--check-gui") == 0, "the window cannot be created"
with tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    track = np.array([[0, 0, 0], [0, 3, 0], [0, 0, 0], [0, 3, 0], [0, 6, 0]], float)
    time = (100 + np.arange(5.0)) * S
    cloud = write_las(folder / "cloud.laz", track + [2, 0, 0], time)
    track = write_las(folder / "track.laz", track, time)
    for cumulative, legs in (("false", 1), ("true", 2)):
        config = folder / f"{cumulative}.yaml"
        config.write_text(f"therion:\n  cumulative_step: {cumulative}\n  survey_name: smoke\n")
        output = folder / f"{cumulative}.th"
        code = run("--config", str(config), "--cloud", cloud, "--track", track, "--output", str(output))
        assert code == 0 and output.is_file(), f"cumulative={cumulative}: exit code {code}"
        text = output.read_text("utf-8")
        found = len(re.findall(r"^    \d+ +\d+ ", output.read_text("utf-8"), re.M))  # legs
        assert found == legs, f"cumulative={cumulative}: {found} legs, expected {legs}"
    assert run("--config", str(folder / "none.yaml")) == 1, "a failure must give exit code 1"
print("Package OK")

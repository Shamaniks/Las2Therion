"""Build the standalone application into dist/las2therion (run from anywhere).

usage: python standalone/build.py
"""
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
APP = ROOT / "dist" / "las2therion"

subprocess.run(
    [
        sys.executable, "-m", "PyInstaller", "--clean", "--noconfirm", "--noconsole",
        "--name", "las2therion",
        "--distpath", str(ROOT / "dist"),
        "--workpath", str(ROOT / "build" / "pyinstaller"),
        "--specpath", str(ROOT / "build"),
        "--paths", str(HERE),
        "--paths", str(ROOT / "python"),
        "--collect-all", "laspy",
        "--hidden-import", "lazrs",
        "--exclude-module", "pytest",
        "--exclude-module", "pluggy",
        str(HERE / "gui.py"),
    ],
    check=True,
)
# Next to the executable, where the user can edit it.
shutil.copy(HERE / "config.yaml", APP)
shutil.copy(ROOT / "LICENSE", APP)

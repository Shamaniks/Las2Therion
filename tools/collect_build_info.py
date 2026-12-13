"""Collect the facts needed to fix the Python link settings and data types for your build.

usage: python collect_build_info.py <CloudCompare source dir> <CloudCompare build dir> <Python Runtime source dir>
Writes build_info.zip to the current folder. Please look inside before sending it:
it contains local file paths.
"""
import io
import re
import subprocess
import sys
import zipfile
from pathlib import Path

if len(sys.argv) != 4:
    sys.exit(__doc__)
source, build, runtime = (Path(a).resolve() for a in sys.argv[1:])

report = io.StringIO()
print(f"platform: {sys.platform}", file=report)
for repo in (source, runtime):
    for args in (["log", "-1", "--format=%H %cd"], ["status", "--short"], ["submodule", "status", "--recursive"]):
        result = subprocess.run(["git", "-C", str(repo), *args], capture_output=True, text=True)
        print(f"\n$ git -C {repo.name} {' '.join(args)}\n{result.stdout}{result.stderr}", file=report)

wanted = re.compile(r"python|pybind|Qt[56]?_DIR|CMAKE_(BUILD_TYPE|GENERATOR|CXX_COMPILER|PREFIX_PATH|INSTALL_PREFIX)|PLUGIN_", re.I)
cache = build / "CMakeCache.txt"
print(f"\n== {cache} (filtered)", file=report)
if cache.is_file():
    for line in cache.read_text(errors="replace").splitlines():
        if not line.startswith(("#", "//")) and wanted.search(line.split("=")[0]):
            print(line, file=report)
else:
    print("NOT FOUND", file=report)

names = {"CCTypes.h", "ScalarField.h", "LasScalarFieldLoader.cpp", "Plugins.cmake",
         "PythonInterpreter.cpp", "PythonPlugin.cpp", "PythonConfig.cpp"}
with zipfile.ZipFile("build_info.zip", "w", zipfile.ZIP_DEFLATED) as archive:
    found = []
    for label, repo in (("cloudcompare", source), ("runtime", runtime)):
        for path in repo.rglob("*"):
            if path.name in names and path.is_file():
                archive.write(path, f"{label}/{path.relative_to(repo).as_posix()}")
                found.append(path)
    print(f"\ncollected: {sorted(p.name for p in found)}", file=report)
    print(f"missing: {sorted(names - {p.name for p in found})}", file=report)
    archive.writestr("report.txt", report.getvalue())
print("wrote build_info.zip")

# Las2Therion

A CloudCompare plugin that turns a measurement point cloud and its trajectory into a
[Therion](https://therion.speleo.sk) `.th` survey. It replaces the LAS-to-Therion pipeline of
[heetei-recon](https://github.com/Shamaniks/heetei-recon). Deviations and limitations are
listed in [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

A [standalone application](standalone/README.md) offers the same export without CloudCompare.

## Requirements
- CloudCompare built from source (Qt 6), with the LAS plugin.
- [CloudCompare-PythonRuntime](https://github.com/tmontaigu/CloudCompare-PythonRuntime) on Linux,
  including the change that promotes the loaded `libpython` to `RTLD_GLOBAL`.
- Python 3.13 with NumPy and SciPy in the environment Python Runtime uses
  (`cloudcompare/python/requirements.txt`).

## Python environment (Windows)
**Plugins > Las2Therion: Setup Python Environment** (or `setup.bat` from the package) reuses a 64-bit
Python 3.13 or, after asking, installs 3.13.17 from python.org for the current user. It then creates
`%LOCALAPPDATA%\Las2Therion\.venv` and installs `requirements.txt`. No administrator rights are needed.
The log is `%LOCALAPPDATA%\Las2Therion\setup.log`. Python Runtime does **not** use this environment
yet (KI-20).

`setup.bat` options: `-Check` (report only), `-Yes` (install Python without asking), `-Root <folder>`.

## Build
For a distributable library, CI and the ABI rules, see [BUILDING.md](BUILDING.md).

Put this folder at `CloudCompare/plugins/private/Las2Therion` (the name must match), then:

    cmake -S <CloudCompare> -B <build> -DPLUGIN_LAS2THERION=ON \
          -DLAS2THERION_PYTHON_INCLUDE_DIR=<folder with Python.h> \
          -DLAS2THERION_PYTHON_LIBRARY=<the libpython Python Runtime links>
    cmake --build <build> --target Las2Therion

The two Python paths must match Python Runtime's (`_Python_INCLUDE_DIR` and
`_Python_LIBRARY_RELEASE` in `CMakeCache.txt`).

To run from the build tree without installing:

    export CC_PLUGIN_PATH=<build>/plugins/private/Las2Therion

The build also assembles `<build>/Las2Therion-package/` (library plus `Las2Therion_python/`), which
can be copied as it is into a plugins folder. The Python package is looked up in this order:
`LAS2THERION_PYTHON_DIR`, `Las2Therion_python/` next to the library, then `Las2Therion_python/` in the build tree. After editing Python files, rebuild the `Las2Therion` target and restart CloudCompare.

## Use
1. In CloudCompare, load the measurement cloud and the trajectory (keep **Gps Time** ticked in the
   LAS dialog) and do the preprocessing there: [Subsampling](docs/SUBSAMPLING.md) (in the Las2Therion menu):
   Voxel for the measurement cloud, Cumulative Step or Direct Step for the trajectory.
   The export uses the points exactly as they are: it does not thin anything.
   If CloudCompare offers a global shift, accept it.
2. **Plugins > Las2Therion > export survey** (also on the toolbar).
3. Choose the measurement cloud and the trajectory. If exactly two clouds are selected or loaded,
   the larger is preselected as the measurement cloud.
4. Enter the survey name and the output file, then press **Execute**.

**Every trajectory point becomes a station**, in stored order, and consecutive points form the
legs. A trajectory with thousands of points produces a large survey and may take longer to
process. Reduce it beforehand with [Subsampling](docs/SUBSAMPLING.md) if needed.

| Input | Meaning |
|---|---|
| Survey name | Latin letters, digits, `_ - .`; dots become `_` in the file |
| Output file | Full path of the `.th` file; the last values are remembered |

## Architecture

    ExportDialog -> ExportJob -> CloudData     (GUI thread: extraction)
                              -> PythonBridge  (worker thread, in Runtime's interpreter)
                                   -> las2therion.bridge -> api.build_survey
                                        -> therion.py -> .th

The plugin never initialises or finalises Python.

## Data contract

| Item | C++ to Python | Notes |
|---|---|---|
| Measurement XYZ | `double[3N]`, metres | global coordinates (`toGlobal3d`), as loaded |
| Measurement GPS Time | `double[N]` | scalar field value, taken as nanoseconds |
| Trajectory XYZ | `double[3M]`, metres | global coordinates, in stored order; each point is a station |
| Trajectory GPS Time | `double[M]` | same clock as the cloud |
| Survey name | UTF-8 string | |
| Output path | UTF-8 string | absolute; folders are created |

Arrays are copied once out of CloudCompare's `float32` storage and reach NumPy as read-only
views without a second copy. They are valid only during the call. Python returns statistics
as JSON. Coordinates are CloudCompare's global coordinates, so the LAS scale and offset are never
applied again; each entity's own global shift is added back so the two stay in one frame.

Array-level API, usable without CloudCompare:

    from las2therion.api import build_survey
    stats = build_survey(cloud_xyz, cloud_time_ns, track_xyz, track_time_ns,
                         survey_name="cave", output_path="/tmp/cave.th")

## Tests

    PYTHONPATH=python:cloudcompare/python python -m pytest tests cloudcompare/tests   # Windows: use ; instead of :
    powershell -ExecutionPolicy Bypass -File tests\test_setup.ps1    # setup script; needs Python 3.13
    powershell -ExecutionPolicy Bypass -File tests\test_install.ps1  # install logic, with a mock installer

`cloudcompare/tests/subsampling_test.cpp` checks Subsampling against the CloudCompare libraries.
`cloudcompare/tests/bridge_harness.cpp` checks the interpreter/GIL handling without CloudCompare.
To check a result: `therion` with a `thconfig` containing `source <file>.th` and
`export database -o db.sql`.

## Troubleshooting

| Symptom | What to do |
|---|---|
| Plugin not listed | Check `CC_PLUGIN_PATH` and that you start the CloudCompare built from the same tree |
| "Python is not initialized" | Python Runtime is not loaded; check its messages in the console |
| "scipy is not available" | Install SciPy into the prefix named in the message, then restart |
| "Python Runtime is busy" | A script is running or Python plugins are still loading |
| "has no GPS Time field" | Reload the LAS file with Gps Time ticked |
| Warning about GPS Time resolution | See KI-07 |
| Clouds "do not overlap in GPS Time" | They are from different sessions, or one field was rescaled |

The menu also has **Python self-test**, which logs the Python library, versions and GIL state.

## Platform status
Linux only. Windows and macOS are untested.

## Repository layout

| Path | Contents |
|---|---|
| `python/` | `las2therion`, the backend: NumPy arrays in, Therion file out. No GUI or CloudCompare code |
| `cloudcompare/` | plugin C++ code, its Python glue (`las2therion_cloudcompare`) and environment setup |
| `standalone/` | Tkinter application, its LAS reading, YAML configuration and packaging |
| `CMakeLists.txt`, `Las2Therion.qrc`, `info.json` | must stay at the root for CloudCompare's `AddPlugin` |

Another frontend installs the backend with `pip install ./python`, then:

    from las2therion import build_survey, Las2TherionError, Cancelled

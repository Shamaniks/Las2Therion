# Las2Therion

A CloudCompare plugin that turns a measurement point cloud and its trajectory into a
[Therion](https://therion.speleo.sk) `.th` survey. It replaces the LAS-to-Therion pipeline of
[heetei-recon](https://github.com/Shamaniks/heetei-recon). Deviations and limitations are
listed in [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

## Requirements
- CloudCompare built from source (Qt 6), with the LAS plugin.
- [CloudCompare-PythonRuntime](https://github.com/tmontaigu/CloudCompare-PythonRuntime) on Linux,
  including the change that promotes the loaded `libpython` to `RTLD_GLOBAL`.
- Python 3.13 with NumPy and SciPy in the environment Python Runtime uses
  (`python/requirements.txt`).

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
`LAS2THERION_PYTHON_DIR`, `Las2Therion_python/` next to the library, then `python/` in the source tree. Restart CloudCompare after editing Python files.

## Use
1. Load the measurement cloud and the trajectory. Keep **Gps Time** ticked in the LAS dialog.
   If CloudCompare offers a global shift, accept it.
2. **Plugins > Las2Therion > export survey** (also on the toolbar).
3. Check the two selectors. If exactly two clouds are selected or loaded, the larger is
   preselected as the measurement cloud.
4. Set the options and the output file, then press **Execute**.

| Option | Default | Meaning |
|---|---|---|
| Subsampling | Spatial | Applied to the measurement cloud only; the loaded cloud is not modified |
| Minimum distance | 0.41 m | Spatial mode |
| Octree level | 7 | Octree mode: one point per cell, the one nearest the cell centre |
| Station step | 5 m | Straight-line distance between pseudostations |
| Survey name | `survey` | Latin letters, digits, `_ - .`; dots become `_` |

The last values used are remembered. An existing octree is reused; otherwise one is computed
and added to the DB tree.

## Architecture

    ExportDialog -> ExportJob -> CloudData     (GUI thread: octree, subsampling, extraction)
                              -> PythonBridge  (worker thread, in Runtime's interpreter)
                                   -> las2therion.bridge -> api.build_survey
                                        -> stations.py, therion.py -> .th

The plugin never initialises or finalises Python.

## Data contract

| Item | C++ to Python | Notes |
|---|---|---|
| Measurement XYZ | `double[3N]`, metres | global coordinates (`toGlobal3d`), after subsampling |
| Measurement GPS Time | `double[N]` | scalar field value, taken as nanoseconds |
| Trajectory XYZ | `double[3M]`, metres | global coordinates, never subsampled, in stored order |
| Trajectory GPS Time | `double[M]` | same clock as the cloud |
| Step distance | `double`, metres | greater than 0 |
| Survey name | UTF-8 string | |
| Output path | UTF-8 string | absolute; folders are created |

Arrays are copied once out of CloudCompare's `float32` storage and reach NumPy as read-only
views without a second copy. They are valid only during the call. Python returns statistics
as JSON; intensity is not used.

Array-level API, usable without CloudCompare:

    from las2therion.api import build_survey
    stats = build_survey(cloud_xyz, cloud_time_ns, track_xyz, track_time_ns,
                         step_meters=5.0, survey_name="cave", output_path="/tmp/cave.th")

## Tests

    PYTHONPATH=python python -m pytest tests

`tests/bridge_harness.cpp` checks the interpreter/GIL handling without CloudCompare.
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

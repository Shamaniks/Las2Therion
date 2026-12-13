# Las2Therion (skeleton)

CloudCompare plugin with one action, **Python self-test**. No data processing yet.

## Build (in-tree)
Put this folder at `CloudCompare/plugins/private/Las2Therion` (the folder name must match), then:

    cmake -S <CloudCompare> -B <build> -DPLUGIN_LAS2THERION=ON \
          -DLAS2THERION_PYTHON_INCLUDE_DIR=<folder with Python.h> \
          -DLAS2THERION_PYTHON_LIBRARY=<the libpython Python Runtime links>
    cmake --build <build> --target Las2Therion

The two Python paths must be the ones Python Runtime was built with
(`_Python_INCLUDE_DIR` and `_Python_LIBRARY_RELEASE` in `CMakeCache.txt`).
`tools/collect_build_info.py` gathers them.

## Run
The package folder defaults to `python/` in the source tree.
Set `LAS2THERION_PYTHON_DIR` to override it.

## Tested
On Linux, in a rebuild of CloudCompare `99d4ad28`: the plugin builds and is loaded by
CloudCompare's `ccPluginManager`. The Python bridge is exercised by `tests/bridge_harness.cpp`,
which imitates Python Runtime. The self-test has not yet been run inside a real CloudCompare.

# Building the plugin as a standalone library

Status: the **Linux** build below was run (Ubuntu, against CloudCompare `v2.14.0` and against an
earlier master commit). The **Windows** build and the GitHub workflow have **not been run yet**.

## What must match

A plugin uses CloudCompare's C++ classes directly (`ccPointCloud`, `ccOctree`, ...). Their layout
changes between versions, so a plugin built for one CloudCompare can crash another. Between a
2026-11 master commit and `v2.14.0`, `ccOctree.h` and `ccPointCloud.h` already differ.

| Item | Must match | Notes |
|---|---|---|
| CloudCompare source | exact tag (or commit) of the host | build against the same source and CMake options that change types (`CCCORELIB_SCALAR_DOUBLE`, ...) |
| Qt | major version 6; plugin's Qt minor <= host's | `v2.14.0`'s `pixi.lock` pins Qt 6.9.3 (conda-forge) |
| Compiler (Windows) | MSVC, same family as the host (Visual Studio 2022) | MinGW and clang-cl output is not compatible with an MSVC host |
| Compiler (Linux) | GCC or Clang with the host's libstdc++ | |
| Build type | Release | on Windows, a Debug plugin needs `python3XY_d.lib` and debug Qt |
| Python | **same major.minor as the Python Runtime in the host** | on Windows look for `python3XY.dll` in the CloudCompare folder |
| Python Runtime | none at build time | only needed when the plugin runs, together with NumPy and SciPy in its environment |

Check the host: `Qt6Core.dll`'s file version (Windows) or `ldd CloudCompare | grep Qt6Core`
(Linux); the Python DLL name; `Help > About` for the CloudCompare version.

CloudCompare 2.14.0 is distributed on Windows (installer and 7z), macOS and as a Flathub package on
Linux. A Flatpak runs in a sandbox with its own Qt and Python, so a library built outside it is
unlikely to load there; build against that runtime, or run your own CloudCompare build.

## Strategy

- **Linux**: build locally against the CloudCompare you run (below). CI produces an Ubuntu 24.04
  build as well (Qt 6.4, glibc 2.39).
- **Windows**: build in GitHub Actions on `windows-latest` (MSVC). Cross-compiling from Linux is
  not worth attempting.

Both need CloudCompare's own libraries, so the build compiles them from the matching source tag
(about 10 minutes). Only the `Las2Therion` target is built, never the whole application.

## Linux, locally

Dependencies (Fedora: `dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel qt6-qtsvg-devel
qt6-qttools-devel mesa-libGLU-devel python3-devel`; Ubuntu: `apt install cmake ninja-build
qt6-base-dev qt6-svg-dev qt6-tools-dev qt6-tools-dev-tools libglu1-mesa-dev python3-dev`).

    git clone --branch v2.14.0 --depth 1 --recurse-submodules --shallow-submodules \
        https://github.com/CloudCompare/CloudCompare.git
    git clone <this repository> CloudCompare/plugins/private/Las2Therion
    cd CloudCompare
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DOPTION_BUILD_CCVIEWER=OFF \
          -DPLUGIN_LAS2THERION=ON -DLAS2THERION_PYTHON_VERSION=3.13 -DPython_ROOT_DIR=/usr
    cmake --build build --target Las2Therion --parallel

`LAS2THERION_PYTHON_VERSION` must be the Runtime's Python. To use exact files instead of detection:
`-DLAS2THERION_PYTHON_INCLUDE_DIR=/usr/include/python3.13
-DLAS2THERION_PYTHON_LIBRARY=/usr/lib64/libpython3.13.so`. The configure step prints the Python it chose.

Result: `build/Las2Therion-package/` with `libLas2Therion.so` and `Las2Therion_python/`.
Copy the **whole folder contents** into the host's plugins folder, or point `CC_PLUGIN_PATH` at it.
The plugin looks for the Python package next to itself, then at `LAS2THERION_PYTHON_DIR`.

## Windows, GitHub Actions

`.github/workflows/build.yml` builds Linux and Windows. Run it from the Actions tab
(`Run workflow`) and set the CloudCompare tag, the Python version and the Qt version to match
your installation. A tag `v*` also publishes the zips as a release. Install the package by copying
`Las2Therion.dll` and `Las2Therion_python` into `<CloudCompare>\plugins`.

# Las2Therion standalone application

A Tkinter window over the same `las2therion` backend that the CloudCompare plugin uses.
It reads a measurement cloud and a trajectory (`.las`/`.laz`, with GPS Time in both), thins them
and writes a Therion `.th` file.

## Run from source

Python 3.13 with Tkinter. From the repository root:

    pip install -r standalone/requirements.txt
    pip install ./python
    python standalone/gui.py

Without the window: `python standalone/gui.py --config config.yaml --output cave.th`
(`--cloud` and `--track` override the file).

## Settings

| Field | Configuration key |
|---|---|
| Measurement cloud | `ingestion.cloud_path` |
| Trajectory | `ingestion.track_path` |
| Voxel size, m | `downsampling.voxel_size` |
| Step, m | `therion.step_meters` |
| Use cumulative path distance | `therion.cumulative_step` (off by default) |
| Survey name | `therion.survey_name` |

The output file is chosen for each run and is not stored in a configuration.

- **Save Config** writes everything, including the input paths.
- **Save Parameters** writes the same without the input paths.
- **Load** reads either one. A parameters file keeps the paths already on screen.
- **Run** saves no configuration.

`config.yaml` next to `gui.py` (next to the executable when packaged) is loaded at start.
Relative input paths start at that folder. Keys that the application does not use are preserved;
YAML comments are not.

## Differences from the heetei-recon pipeline

- Voxel subsampling keeps a **random** point of each voxel, not the one with the highest intensity,
  so two runs on the same input can give slightly different wall shots. `downsampling.mode` is ignored.
- `ingestion.mode: chunks` is not supported.
- Coordinates include the LAS offset, and the 30 m assignment limit is gone (KI-10).

## Build and test

    pip install -r standalone/requirements-build.txt
    pip install ./python
    python -m pytest standalone/tests        # window tests need a display (Linux: xvfb-run)
    python standalone/build.py               # creates dist/las2therion/
    python standalone/tests/smoke_package.py dist/las2therion

`.github/workflows/standalone.yml` does the same on Windows x86_64 (run it from the Actions tab or
push a `v*` tag) and uploads a zip. No release is published.

## Limitations

- Only a Windows x86_64 package is built in CI. macOS is untested.
- There is no progress bar or cancel.
- The executable is not code-signed.

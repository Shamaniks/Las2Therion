# Known issues register

Source behaviour refers to heetei-recon `808d75e`. "Sprint 2" marks corrections deliberately left out of the migration.

## KI-01: GPS Time reduced to whole seconds

- **Location:** `api.py:legacy_seconds` (from heetei-recon `utils/las_reader.py:get_gps_time`)
- **Behaviour:** `round(t / 1e9)` to `uint64`. With true nanosecond data, sub-second resolution is lost before station assignment.
- **Changed in migration:** No
- **Reason:** Preserve the old behaviour in the first release.
- **Verification:** Unit test. **The test files do not look like nanoseconds** (values 2e20 to 1.1e21; read as ns, trajectory poses would be about 58 days apart), so they do not exercise this loss. Check an untouched HDMapping Step 2 export.
- **Planned sprint:** Sprint 2

## KI-02: Unsigned time subtraction wraps

- **Location:** `therion.py:process_cloud_to_therion`; guard in `api.py:build_survey`
- **Behaviour:** Cloud points earlier than the first trajectory point would wrap to about 1.8e19. heetei-recon discarded them through its distance limit; `api.py` now drops them explicitly and reports the count. The `uint64` arithmetic itself is unchanged.
- **Changed in migration:** Yes
- **Reason:** Keeps the original result after the distance limit was removed.
- **Verification:** Unit test. None occur in the test data.
- **Planned sprint:** -

## KI-03: Angular sector boundaries

- **Location:** `therion.py:sort_walls`, `cartesian_to_polar`
- **Behaviour:** Clino of exactly +90 falls outside every sector and is dropped. A compass value just under 360 (for example 359.97) is printed with one decimal as `360.0`; an azimuth that is exactly 360.0 is dropped from wall shots.
- **Changed in migration:** No
- **Reason:** Algorithm behaviour.
- **Verification:** Seen in practice: two wall shots in a survey from CloudCompare-subsampled data printed `360.0`; Therion accepted the file.
- **Planned sprint:** Sprint 2

## KI-04: Station with no point inside any sector

- **Location:** `therion.py:sort_walls`
- **Behaviour:** Originally raised `IndexError`. Now returns no shots for that station.
- **Changed in migration:** Yes
- **Reason:** Crash fix; no effect on any run that did not crash.
- **Verification:** Unit test.
- **Planned sprint:** -

## KI-05: Coordinate precision and global shifts

- **Location:** `CloudData.cpp:extract`
- **Behaviour:** CloudCompare holds coordinates as `float32` local values. The plugin converts each cloud with its own shift and scale to `float64`. Rounding done on import cannot be recovered; a file with large coordinates loaded without a shift loses more.
- **Changed in migration:** Not applicable
- **Reason:** New boundary.
- **Verification:** GUI run with UTM-sized coordinates and different shifts per entity: all 26 legs identical to the baseline.
- **Planned sprint:** -

## KI-06: Trajectory order is trusted

- **Location:** `api.py:build_survey`, `therion.py`
- **Behaviour:** Point order is travel order and nothing sorts by time. Backward steps give a warning. Any thinning of the trajectory must keep that order. A trajectory that ends before it starts is now rejected.
- **Changed in migration:** Validation only
- **Reason:** The original produced meaningless output in that case.
- **Verification:** Unit test.
- **Planned sprint:** Sprint 2 (sorting policy)

## KI-07: GPS Time precision inside CloudCompare

- **Location:** CloudCompare `ScalarField` (`float32` plus a `double` offset taken from the first stored value); LAS reader
- **Behaviour:** `getValue()` returns `double`, which restores nothing. If the field starts with 0 (possible with 'Ignore fields with default values'), the offset is 0 and resolution is far worse. The plugin logs the resolution and warns above 0.1 s.
- **Changed in migration:** Reported, not changed
- **Reason:** CloudCompare limitation.
- **Verification:** Test files: the warning appears (read as ns), yet all legs match and their timestamps already fit `float32` offsets. Not measured on a raw export.
- **Planned sprint:** Sprint 2

## KI-10: No distance limit on assignment

- **Location:** `therion.py:process_cloud_to_therion`
- **Behaviour:** Every remaining point is assigned to a station, however far.
- **Changed in migration:** Yes
- **Reason:** Agreed earlier. See KI-02 for the one side effect.
- **Verification:** Reference comparison.
- **Planned sprint:** -

## KI-11: Time weight depends on survey length

- **Location:** `therion.py:process_cloud_to_therion` (`time_weight=256`)
- **Behaviour:** The whole survey spans 256 units on the time axis of the 4D search, so the space/time balance changes with duration.
- **Changed in migration:** No
- **Reason:** Algorithm behaviour.
- **Verification:** By reading.
- **Planned sprint:** Sprint 2

## KI-12: Farthest-point selection keeps outliers

- **Location:** `therion.py:sort_walls`
- **Behaviour:** The farthest point in each of 16 x 8 sectors becomes a shot; no range or visibility filter. Stations with no nearby points can get long shots to distant ones.
- **Changed in migration:** No
- **Reason:** Algorithm behaviour.
- **Verification:** Seen on the test data (up to 36 m).
- **Planned sprint:** Sprint 2

## KI-13: Wall-shot loop cost

- **Location:** `therion.py:process_cloud_to_therion`
- **Behaviour:** One pass over all points per station: time grows with points x stations. Every trajectory point is a station, so an unthinned trajectory is very slow (see KI-19).
- **Changed in migration:** No
- **Reason:** Performance, not behaviour.
- **Verification:** About 1 s for 1,002,491 points and 27 stations. Larger clouds untested.
- **Planned sprint:** Sprint 2

## KI-14: Survey has no absolute position

- **Location:** `therion.py:TherionSurveyData.serialize`
- **Behaviour:** No `fix`; declination is 0 and +Y is written as north.
- **Changed in migration:** No
- **Reason:** Output format preserved.
- **Verification:** By reading.
- **Planned sprint:** Sprint 2

## KI-15: Added input checks

- **Location:** `api.py`, `ExportDialog.cpp`
- **Behaviour:** Non-finite coordinates, clouds that do not overlap in time, invalid survey names and fewer than two trajectory points are rejected.
- **Changed in migration:** Yes
- **Reason:** Required error handling; valid input is processed as before.
- **Verification:** Unit tests.
- **Planned sprint:** -

## KI-16: GIL is released while processing

- **Location:** `ExportJob.cpp`
- **Behaviour:** Python Runtime expects the GUI thread to hold the GIL. The plugin releases it only while a modal window blocks other actions. A third-party Python callback that fires from a timer without taking the GIL could still crash.
- **Changed in migration:** Not applicable
- **Reason:** Needed to keep the window responsive.
- **Verification:** Repeated runs and cancel in the GUI. Not tested with other Python plugins active.
- **Planned sprint:** Monitor

## KI-17: Cancel is not immediate

- **Location:** `ExportJob.cpp`, `api.py`
- **Behaviour:** Cancel takes effect between stages and between stations, not inside the nearest-neighbour search or file extraction.
- **Changed in migration:** Not applicable
- **Reason:** Those steps cannot be interrupted.
- **Verification:** Cancel tested on a long run.
- **Planned sprint:** -

## KI-18: Unused function not migrated

- **Location:** heetei-recon `utils/therion.py:compute_step_geometry`
- **Behaviour:** It was never called and could not run.
- **Changed in migration:** Yes (removed)
- **Reason:** Dead code.
- **Verification:** By reading.
- **Planned sprint:** -

## KI-19: Every trajectory point is a station
- **Location:** `api.py:build_survey`, `therion.py:process_cloud_to_therion`
- **Behaviour:** The plugin no longer thins the trajectory (the old `spatial_step_downsampling` step was removed). A 179,080-point trajectory would give 179,080 stations and 179,079 legs.
- **Changed in migration:** Yes (removal requested).
- **Reason:** Preprocessing is a separate step before the export; see the Step Downsampling
  tool ([docs/STEP_DOWNSAMPLING.md](docs/STEP_DOWNSAMPLING.md)).
- **Verification:** With a trajectory thinned beforehand, the output equals the old pipeline's with the same stations. Not run on an unthinned trajectory.
- **Planned sprint:** -

## KI-20: The set-up environment is not used by the plugin
- **Location:** `setup_env.ps1`, `SetupDialog.cpp`
- **Behaviour:** `%LOCALAPPDATA%\Las2Therion\.venv` is created, but export and self-test run in Python Runtime's environment as before.
- **Changed in migration:** Not applicable
- **Reason:** Connecting the two is a separate task.
- **Verification:** By reading.
- **Planned sprint:** Not scheduled

## KI-21: Automatic installation is pinned to Python 3.13.17
- **Location:** `setup_env.ps1`
- **Behaviour:** 3.13.17 is the last 3.13 with a Windows installer. Later security releases are source only and are not installed. An existing 3.13.x of any patch level is reused.
- **Changed in migration:** Not applicable
- **Reason:** Only official python.org installers are used.
- **Verification:** python.org release pages.
- **Planned sprint:** Revisit when the CloudCompare target moves to a newer Python

## KI-22: Cancelling during the Python installation
- **Location:** `SetupDialog.cpp`, `setup_env.ps1`
- **Behaviour:** Cancelling or closing stops all setup processes. An installation stopped half way is repaired by the next run (`python-install.pending`). The Windows Installer service is outside the process tree and may finish its current step; the dialog waits for it for a limited time (15 s), then says so and can be closed. Its lock does not identify the owner. A `setup.bat` console closed during the installation can leave the installer running.
- **Changed in migration:** Not applicable
- **Reason:** No process may be left working unsupervised.
- **Verification:** Mock processes; not on real Windows.
- **Planned sprint:** -

## Removed code
Subsampling and octree handling (`CloudData::subsample`), the station step (`stations.py`,
`step_meters`), and every related setting, dialog control and dependency were removed.
Intensity is not used anywhere. The legacy project is unchanged.

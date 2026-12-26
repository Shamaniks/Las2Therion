# Subsampling

Makes a thinner copy of a point cloud or a trajectory. Every kept point is an input point.

| Method | Use | Parameter |
|---|---|---|
| Voxel | Thin a cloud evenly in space | voxel edge length |
| Cumulative Step | Thin a trajectory by distance travelled | step |
| Direct Step | Thin a trajectory by straight-line distance | step |

## Where the code is

| Part | Location | Responsibility |
|---|---|---|
| Shared backend | `python/las2therion/voxel_subsampling.py`, `step_subsampling.py` | Choose which points to keep. The only implementations. |
| CloudCompare bridge | `cloudcompare/python/las2therion_cloudcompare/bridge.py` (`subsample`), `cloudcompare/src/PythonBridge.cpp` | Passes coordinates to Python and indices back. |
| CloudCompare frontend | `cloudcompare/src/SubsamplingDialog.cpp`, `SubsamplingJob.cpp`, `Las2TherionPlugin.cpp` | Dialog, new cloud, DB Tree. |

The backend imports only NumPy and the `las2therion` package. It returns indices, so each frontend
keeps every per-point attribute by applying them to its own data.

## Using it

**CloudCompare:** select one point cloud, run **Plugins > Las2Therion > Subsampling** and choose the
method. Voxel size defaults to 0.1 m and each step to 5 m (range 0.001 to 1000000). Switching
methods in the open dialog keeps the value entered for each. The method is remembered between
sessions once you press OK. This needs Python Runtime with NumPy and SciPy, as the export does.

After success the new cloud is shown and the input is unticked in the DB Tree, not deleted. On an
error or cancel nothing changes.

The selection runs in a worker thread, so the window keeps repainting and can be moved or resized.
There is no progress bar or cancel: until the result arrives, clicks, keys and closing the window
are ignored and a wait cursor is shown. Reading the coordinates, building the new cloud and the
first import of NumPy and SciPy still happen on the GUI thread.

**Python (a standalone frontend or a script):** install `python/` (`pip install ./python`), then:

```python
from las2therion import step_subsample, voxel_subsample

keep = voxel_subsample(xyz, 0.1)          # xyz: (N, 3), metres
# keep = voxel_subsample(xyz, 0.1, seed=1)            # repeatable choice
# keep = step_subsample(xyz, 5.0)                     # Cumulative Step; xyz in travel order
# keep = step_subsample(xyz, 5.0, cumulative=False)   # Direct Step
xyz, gps_time = xyz[keep], gps_time[keep]  # apply to every per-point array
```

An optional `progress(stage, done, total)` callable may return `False` to cancel, which raises
`Cancelled`. Invalid input raises `Las2TherionError`.

## Voxel

The grid starts at the minimum x, y and z of the cloud. A point lies in voxel
`floor((point - minimum) / size)`, so a point on a face belongs to the upper voxel. One point of
each occupied voxel is chosen at random and no centroids are calculated. The result keeps the input
order. In CloudCompare the choice differs from run to run.

## Step methods

Both methods visit the points in order and always keep the first and the last one. No points are
interpolated, sorted or compared with anything but their predecessor or the last kept point.

**Cumulative Step**: add the length of each consecutive segment. When the total
is `>= step`, keep the current point and set the total to 0. The excess is discarded, not carried
over, so there are no fixed thresholds `k, 2k, 3k`: for segments 7, 4, 1 and `k = 5` the result is
indices 0, 1, 3. The path between two kept points is at least the step (except before the last
point), but their straight-line distance can be much smaller where the path turns or doubles back.

**Direct Step**: keep the current point when its straight-line distance from the last kept
point is `>= step`. Movement that stays within one step of that point is dropped, however long the
path: an excursion or a loop can disappear entirely.

For x = 0, 3, 0, 3, 6 and a step of 5, the cumulative mode keeps indices 0, 2, 4 and the direct
mode 0, 4.

**Edit > Subsample > Space** is different from both: it compares points by distance wherever they
are in the sequence.

## CloudCompare output

The frontend passes the stored coordinates, without the global shift, and `size × global scale`.
It then builds the cloud with `CCCoreLib::ReferenceCloud` and `ccPointCloud::partialClone()`, which
copies coordinates, scalar fields (GPS Time unchanged), colours, normals and the other attributes,
global shift and scale, and applicable children. A copy with a warning or a missing scalar field is
rejected. The result is named `<input>.voxel_<s>m` or `<input>.step_<k>m`, added next to the input with
`ccMainAppInterface::addToDB()` (no dimension check), and then owned by CloudCompare. The input's
data is not changed; it is only disabled (unticked). On an error nothing is added.

## Edge cases and limitations

- The backend returns no indices for an empty input; the plugin refuses an empty cloud with an
  error and creates nothing. One point gives `[0]`.
- A stop adds no distance. The last point is kept even if it repeats the previous kept position.
- A segment longer than the step keeps its end point once.
- In direct mode, position noise larger than the step keeps extra points while standing still.
- NaN or infinite coordinates raise an error naming the point. CloudCompare v2.14.0 replaces a point
  containing NaN with `(0, 0, 0)` while loading, so such points cannot be detected there and add
  false distance.
- No tolerance is applied. Where the path length is mathematically exactly the step, floating-point
  rounding can move the selection by one point. CloudCompare stores coordinates as `float32`.
- In cumulative mode, position noise adds to the path length, including while standing still.
- The step loop is plain Python: 3 million synthetic points took 0.3 s on the test machine.

## Tests

- `tests/test_step_subsampling.py`, `test_voxel_subsampling.py`: the algorithms; need only NumPy, SciPy and pytest.
- `cloudcompare/tests/subsampling_test.cpp`: the dialog, and C++ to Python to new cloud, against the
  CloudCompare libraries; the build command is at its top.

# Step Downsampling

Thins a trajectory by distance travelled, keeping its point order.

## Where the code is

| Part | Location | Responsibility |
|---|---|---|
| Shared backend | `python/las2therion/step_downsampling.py` | Chooses which points to keep. The only implementation. |
| CloudCompare bridge | `cloudcompare/python/las2therion_cloudcompare/bridge.py` (`downsample`), `cloudcompare/src/PythonBridge.cpp` | Passes coordinates to Python and indices back. |
| CloudCompare frontend | `cloudcompare/src/StepDownsamplingJob.cpp`, `Las2TherionPlugin.cpp` | Selection, dialog, progress, new cloud, DB Tree. |

The backend imports only NumPy and the `las2therion` package. It returns indices, so each frontend
keeps every per-point attribute by applying them to its own data.

## Using it

**CloudCompare:** select one point cloud, run **Plugins > Las2Therion > Step Downsampling** and enter
the step in metres (default 5, range 0.001 to 1000000). This needs Python Runtime with NumPy and
SciPy, as the export does.

**Python (a standalone frontend or a script):** install `python/` (`pip install ./python`), then:

```python
from las2therion import step_downsample

keep = step_downsample(xyz, 5.0)          # xyz: (N, 3), travel order, metres
xyz, gps_time = xyz[keep], gps_time[keep]  # apply to every per-point array
```

An optional `progress(stage, done, total)` callable may return `False` to cancel, which raises
`Cancelled`. Invalid input raises `Las2TherionError`.

## Algorithm

1. Keep the first point. Set the travelled distance to 0.
2. Visit the points in order and add the length of each consecutive segment.
3. When the travelled distance is `>= step`, keep the current point and set the distance to 0.
4. Keep the last point if it is not kept already.

The excess over the step is discarded, not carried over, so there are no fixed thresholds
`k, 2k, 3k`. For segments 7, 4, 1 and `k = 5` the result is indices 0, 1, 3; fixed thresholds would
give 0, 1, 2, 3. No points are interpolated, sorted or compared by proximity.

The distance between two kept points is at least the step along the path (except before the last
point). It can exceed the step by up to one segment, and their straight-line distance can be much
smaller where the path turns or doubles back. **Edit > Subsample > Space** is different: it compares
points by distance wherever they are in the sequence, so it can drop a return pass.

## CloudCompare output

The frontend passes the stored coordinates, without the global shift, and `step × global scale`.
It then builds the cloud with `CCCoreLib::ReferenceCloud` and `ccPointCloud::partialClone()`, which
copies coordinates, scalar fields (GPS Time unchanged), colours, normals and the other attributes,
global shift and scale, and applicable children. A copy with a warning or a missing scalar field is
rejected. The result is named `<input>.step_<k>m`, added next to the input with
`ccMainAppInterface::addToDB()` (no dimension check), and then owned by CloudCompare. The input is
not changed. On an error or cancel nothing is added.

## Edge cases and limitations

- An empty input gives no indices (the plugin refuses an empty cloud). One point gives `[0]`.
- A stop adds no distance. The last point is kept even if it repeats the previous kept position.
- A segment longer than the step keeps its end point once.
- NaN or infinite coordinates raise an error naming the point. CloudCompare v2.14.0 replaces a point
  containing NaN with `(0, 0, 0)` while loading, so such points cannot be detected there and add
  false distance.
- No tolerance is applied. Where the path length is mathematically exactly the step, floating-point
  rounding can move the selection by one point. CloudCompare stores coordinates as `float32`.
- Position noise adds to the path length, including while standing still.
- The loop is plain Python: 3 million synthetic points took 0.3 s on the test machine. Progress and Cancel
  cover the selection, not reading the cloud or copying the result.

## Tests

- `tests/test_step_downsampling.py`: the algorithm; needs only NumPy, SciPy and pytest.
- `cloudcompare/tests/step_downsampling_test.cpp`: C++ to Python to new cloud, against the
  CloudCompare libraries; the build command is at its top.

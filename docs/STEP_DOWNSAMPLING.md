# Step Downsampling

**Plugins > Las2Therion > Step Downsampling** thins a trajectory by distance travelled.
Select exactly one point cloud, enter the step `k` in metres (default 5, range 0.001 to 1000000).

## Algorithm

1. Retain the first point. Set the travelled distance to 0.
2. Visit the points in stored order and add the length of each consecutive segment.
3. When the travelled distance is `>= k`, retain the current point and set the distance to 0.
4. Retain the last point if it is not retained already.

The excess over `k` is discarded, not carried over, so there are no fixed thresholds `k, 2k, 3k`.
No points are interpolated or sorted, and no scalar field is read.

| Segments, m (k = 5) | Retained indices | Fixed thresholds would give |
|---|---|---|
| 2, 2, 3, 1, 4, 2 | 0, 3, 5, 6 | 0, 3, 5, 6 (same) |
| 7, 4, 1 | 0, 1, 3 | 0, 1, 2, 3 |

The distance between two retained points is at least `k` along the path (except before the last
point). It can exceed `k` by up to one segment, and their straight-line distance can be much
smaller than `k` where the path turns or doubles back.

## Difference from Spatial Subsampling

**Edit > Subsample > Space** keeps points by their distance to one another, wherever they are in
the sequence. Where a trajectory returns to an earlier place, it can drop the later pass and leave
long gaps between consecutive points. Step Downsampling only looks at the path, in order.

## Output

`StepDownsampling::createCloud()` (`cloudcompare/src/StepDownsampling.cpp`):

- `CCCoreLib::ReferenceCloud` collects the retained indices.
- `ccPointCloud::partialClone()` makes an independent copy in that order: coordinates, scalar
  fields (with their offsets, so GPS Time is identical), colours, normals, waveforms, scan grids,
  applicable child entities, global shift and scale, metadata and display settings.
  `copyGlobalShiftAndScale()` is not called again: `partialClone()` already does it.
- The copy is rejected if `partialClone()` reports a warning or a scalar field is missing
  (a field that cannot be added raises no warning in v2.14.0).
- It is named `<input>.step_<k>m` and set enabled and visible.

## Ownership and DB Tree

The caller owns the returned cloud. The plugin adds it under the input's parent, if there is one
(as **Edit > Subsample** does), and calls `ccMainAppInterface::addToDB()`, which inserts it there
or at the root. From then on CloudCompare owns it. `checkDimensions` is off, so no global shift
dialog can move the output away from the input. The input is not changed, disabled or deleted.
On an error or cancel nothing is added.

## Edge cases and limitations

- Zero-length segments add nothing, so a stop never adds points. The exception is step 4: a
  final point is kept even if it has the same position as the previous retained point.
- A segment longer than `k` retains its end point once.
- An empty cloud is refused. A one-point cloud gives a one-point copy.
- A NaN or infinite coordinate aborts with the point index. However, CloudCompare v2.14.0's
  `PointCloudTpl::addPoint()` replaces a point containing NaN with `(0, 0, 0)` while loading.
  Such points cannot be told apart from real ones and add false distance.
- Distances use the stored `float32` coordinates, divided by the global scale. Where the path
  length is mathematically exactly `k`, rounding can move the selection by one point.
- Noise in the positions adds to the path length, including while standing still.
- The progress bar and Cancel cover the selection pass, not the copy that follows.

## Tests

`cloudcompare/tests/step_downsampling_test.cpp` covers the selection and the output cloud against the CloudCompare
libraries; the build command is at its top. Registration in the DB Tree is checked by hand.

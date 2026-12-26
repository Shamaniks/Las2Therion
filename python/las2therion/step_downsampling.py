"""Thin a trajectory by distance travelled, keeping its point order."""
import math

import numpy as np

from .api import Cancelled, Las2TherionError

# Segments handled between two progress reports; also bounds the temporary memory.
_CHUNK = 65536


def step_downsample(xyz, step, *, cumulative=True, progress=None) -> np.ndarray:
    """Return the indices of the trajectory points to keep, in increasing order.

    xyz: (N, 3) in travel order. The frame may have any origin. Not modified.
    step: distance between one kept point and the next, in the unit of xyz
        (metres for survey data).
    cumulative: how that distance is measured, see below.
    progress: optional callable(stage, done, total) -> bool; False cancels.

    Both modes visit the points in order. The first and the last point are always
    kept; an empty input gives no indices.

    cumulative=True: segment lengths are added up, and the point where the total
    reaches `step` is kept and the total starts again from 0: the excess is not
    carried over. This is the distance travelled along the path.

    cumulative=False: a point is kept when its straight-line distance from the last
    kept point reaches `step`.

    Apply the result to every per-point array to keep the attributes associated.
    """
    step = float(step)
    if not (math.isfinite(step) and step > 0):
        raise Las2TherionError("The step must be a positive number.")
    xyz = np.asarray(xyz, dtype=np.float64)
    if xyz.ndim != 2 or xyz.shape[1] != 3:
        raise Las2TherionError("Trajectory: expected XYZ of shape (N, 3).")
    finite = np.isfinite(xyz).all(axis=1)
    if not finite.all():
        raise Las2TherionError(
            f"Point #{int(np.argmin(finite))} (counting from 0) has a NaN or infinite coordinate."
        )

    count = len(xyz)
    kept = [0] if count else []
    travelled = 0.0
    last = xyz[0].tolist() if count else None
    for start in range(0, count - 1, _CHUNK):
        if progress is not None and progress("Following the trajectory", start, count) is False:
            raise Cancelled("Cancelled by the user.")
        if not cumulative:
            for i, point in enumerate(xyz[start + 1 : start + _CHUNK + 1].tolist(), start + 1):
                if math.dist(point, last) >= step:
                    kept.append(i)
                    last = point
            continue
        delta = np.diff(xyz[start : start + _CHUNK + 1], axis=0)
        # A plain running sum: differences of a cumulative sum would round differently.
        for i, length in enumerate(np.sqrt((delta * delta).sum(axis=1)).tolist(), start + 1):
            travelled += length
            if travelled >= step:
                kept.append(i)
                travelled = 0.0

    if count and kept[-1] != count - 1:
        kept.append(count - 1)
    return np.array(kept, dtype=np.int64)

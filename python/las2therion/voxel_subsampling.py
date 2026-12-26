"""Thin a point cloud to one of its own points per occupied voxel."""
import math

import numpy as np

from .api import Cancelled, Las2TherionError


def voxel_subsample(xyz, voxel_size, *, seed=None, progress=None) -> np.ndarray:
    """Return the indices of the points to keep, in increasing order.

    xyz: (N, 3). The frame may have any origin. Not modified.
    voxel_size: edge length of the cubic voxels, in the unit of xyz (metres for
        survey data).
    seed: passed to numpy.random.default_rng. None picks differently on each call;
        an integer makes the choice repeatable for the same input and NumPy version.
    progress: optional callable(stage, done, total) -> bool; False cancels.

    The grid starts at the minimum x, y and z of the input. A point lies in voxel
    floor((point - minimum) / voxel_size), so a point on a face between two voxels
    belongs to the upper one. One point of each occupied voxel is chosen at random:
    no centroids or other new points are made. An empty input gives no indices.

    Apply the result to every per-point array to keep the attributes associated.
    """
    voxel_size = float(voxel_size)
    if not (math.isfinite(voxel_size) and voxel_size > 0):
        raise Las2TherionError("The voxel size must be a positive number.")
    xyz = np.asarray(xyz, dtype=np.float64)
    if xyz.ndim != 2 or xyz.shape[1] != 3:
        raise Las2TherionError("Point cloud: expected XYZ of shape (N, 3).")
    finite = np.isfinite(xyz).all(axis=1)
    if not finite.all():
        raise Las2TherionError(
            f"Point #{int(np.argmin(finite))} (counting from 0) has a NaN or infinite coordinate."
        )

    count = len(xyz)
    if not count:
        return np.empty(0, dtype=np.int64)

    def report(done):
        if progress is not None and progress("Subsampling by voxels", done, count) is False:
            raise Cancelled("Cancelled by the user.")

    report(0)
    with np.errstate(over="ignore"):
        cells = np.floor((xyz - xyz.min(axis=0)) / voxel_size)
    if not cells.max() < 2.0**62:  # would not fit the integer indices
        raise Las2TherionError("The voxel size is too small for the extent of the cloud.")
    cells = cells.astype(np.int64)

    # Points of one voxel become neighbours in 'order'.
    order = np.lexsort(cells.T)
    cells = cells[order]
    first = np.ones(count, dtype=bool)
    first[1:] = (cells[1:] != cells[:-1]).any(axis=1)
    starts = np.flatnonzero(first)

    kept = _pick_random(order, starts, np.random.default_rng(seed))
    kept.sort()
    report(count)
    return kept.astype(np.int64, copy=False)


def _pick_random(order, starts, rng) -> np.ndarray:
    """One point index per voxel. Voxel v holds order[starts[v]:starts[v + 1]].

    Another selection rule would be a function with the same grouping as its input.
    """
    sizes = np.diff(starts, append=len(order))
    return order[starts + rng.integers(sizes)]

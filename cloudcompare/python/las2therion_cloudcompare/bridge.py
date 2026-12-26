"""Entry points for the C++ plugin, which passes raw float64 buffers."""
import json

import numpy as np

from las2therion.api import build_survey
from las2therion.step_subsampling import step_subsample
from las2therion.voxel_subsampling import voxel_subsample


def run(cloud_xyz, cloud_time, track_xyz, track_time, survey_name, output_path, progress):
    # Zero-copy, read-only views of memory owned by the plugin; valid only during this call.
    xyz = lambda buffer: np.frombuffer(buffer, dtype=np.float64).reshape(-1, 3)
    times = lambda buffer: np.frombuffer(buffer, dtype=np.float64)
    return json.dumps(
        build_survey(
            xyz(cloud_xyz),
            times(cloud_time),
            xyz(track_xyz),
            times(track_time),
            survey_name=survey_name,
            output_path=output_path,
            progress=progress,
        )
    )


def subsample(xyz, method, size):
    """Kept point indices as native uint32 bytes.

    method: "voxel", "cumulative_step" or "direct_step"; size: voxel edge or step.
    """
    points = np.frombuffer(xyz, dtype=np.float64).reshape(-1, 3)
    if method == "voxel":
        kept = voxel_subsample(points, size)
    elif method in ("cumulative_step", "direct_step"):
        kept = step_subsample(points, size, cumulative=method == "cumulative_step")
    else:
        raise ValueError(f"Unknown subsampling method: {method!r}")
    return kept.astype(np.uint32).tobytes()

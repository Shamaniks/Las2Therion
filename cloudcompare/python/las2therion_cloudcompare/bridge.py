"""Entry points for the C++ plugin, which passes raw float64 buffers."""
import json

import numpy as np

from las2therion.api import build_survey
from las2therion.step_downsampling import step_downsample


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


def downsample(xyz, step, cumulative):
    """Kept point indices as native uint32 bytes."""
    points = np.frombuffer(xyz, dtype=np.float64).reshape(-1, 3)
    return step_downsample(points, step, cumulative=cumulative).astype(np.uint32).tobytes()

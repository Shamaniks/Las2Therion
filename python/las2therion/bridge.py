"""Entry point for the C++ plugin: raw float64 buffers in, JSON statistics out."""
import json

import numpy as np

from .api import build_survey


def run(cloud_xyz, cloud_time, track_xyz, track_time, step_meters, survey_name, output_path, progress):
    # Zero-copy, read-only views of memory owned by the plugin; valid only during this call.
    xyz = lambda buffer: np.frombuffer(buffer, dtype=np.float64).reshape(-1, 3)
    times = lambda buffer: np.frombuffer(buffer, dtype=np.float64)
    return json.dumps(
        build_survey(
            xyz(cloud_xyz),
            times(cloud_time),
            xyz(track_xyz),
            times(track_time),
            step_meters=step_meters,
            survey_name=survey_name,
            output_path=output_path,
            progress=progress,
        )
    )

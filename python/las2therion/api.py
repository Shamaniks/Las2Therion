"""LAS-to-Therion processing on arrays. No file input, no preprocessing."""
import re

import numpy as np

from .stations import spatial_step_downsampling
from .therion import process_cloud_to_therion

SURVEY_NAME_PATTERN = r"[A-Za-z0-9_][A-Za-z0-9_.\-]*"


class Las2TherionError(Exception):
    """A problem with the input that the user can act on."""


class Cancelled(Las2TherionError):
    pass


def legacy_seconds(gps_time_ns: np.ndarray) -> np.ndarray:
    """KI-01: exactly what heetei-recon's LasReader.get_gps_time() does."""
    t = np.nan_to_num(gps_time_ns, nan=0.0, posinf=0.0, neginf=0.0)
    if not np.all(t >= 0):
        raise Las2TherionError("GPS Time contains negative values.")
    return np.round(t.astype(np.float64, copy=False) / 1_000_000_000.0).astype(np.uint64)


def _check_cloud(label, xyz, time, minimum):
    if xyz.ndim != 2 or xyz.shape[1] != 3 or time.ndim != 1 or len(xyz) != len(time):
        raise Las2TherionError(f"{label}: expected XYZ (N, 3) and GPS Time (N,) of equal length.")
    if len(xyz) < minimum:
        raise Las2TherionError(f"{label}: needs at least {minimum} point(s), got {len(xyz)}.")
    if not np.isfinite(xyz).all():
        raise Las2TherionError(f"{label}: coordinates contain NaN or infinite values.")


def build_survey(
    cloud_xyz,
    cloud_time_ns,
    track_xyz,
    track_time_ns,
    *,
    step_meters: float,
    survey_name: str,
    output_path: str,
    progress=None,
) -> dict:
    """Write a Therion survey and return statistics about it.

    cloud_xyz, track_xyz: (N, 3) metres, in one common coordinate frame.
    cloud_time_ns, track_time_ns: (N,) GPS Time in nanoseconds, same clock.
    The trajectory must be in travel order.
    progress: optional callable(stage, done, total) -> bool; False cancels.
    """

    def report(stage, done=0, total=0):
        if progress is not None and progress(stage, done, total) is False:
            raise Cancelled("Cancelled by the user.")

    report("Checking input")
    cloud_xyz = np.asarray(cloud_xyz, dtype=np.float64)
    track_xyz = np.asarray(track_xyz, dtype=np.float64)
    cloud_time_ns = np.asarray(cloud_time_ns, dtype=np.float64)
    track_time_ns = np.asarray(track_time_ns, dtype=np.float64)
    _check_cloud("Measurement cloud", cloud_xyz, cloud_time_ns, 1)
    _check_cloud("Trajectory", track_xyz, track_time_ns, 2)

    if not (np.isfinite(step_meters) and step_meters > 0):
        raise Las2TherionError("Step distance must be a positive number.")
    if not re.fullmatch(SURVEY_NAME_PATTERN, survey_name):
        raise Las2TherionError(
            "Survey name may contain only Latin letters, digits, '_', '-' and '.', "
            "and may not start with '-' or '.'."
        )
    if not output_path:
        raise Las2TherionError("No output path given.")

    warnings = []
    cloud_t = legacy_seconds(cloud_time_ns)
    track_t = legacy_seconds(track_time_ns)
    t_first, t_last = track_t[0], track_t[-1]
    if t_last < t_first:
        raise Las2TherionError("Trajectory ends before it starts: it is not in time order.")
    backwards = int(np.count_nonzero(track_t[1:] < track_t[:-1]))
    if backwards:
        warnings.append(f"Trajectory GPS Time goes backwards {backwards} time(s); point order is kept.")
    if t_last == t_first:
        warnings.append("Trajectory GPS Time is constant after conversion to seconds.")
    if cloud_t.max() < t_first or cloud_t.min() > t_last:
        raise Las2TherionError(
            "The measurement cloud and trajectory do not overlap in GPS Time. "
            "Check that they come from the same session."
        )

    # KI-02: in heetei-recon these points wrapped around in unsigned arithmetic and
    # were then discarded by its distance limit. The limit is gone, so drop them here.
    keep = cloud_t >= t_first
    early = int(len(keep) - np.count_nonzero(keep))
    if early:
        warnings.append(f"{early} cloud point(s) are earlier than the trajectory and were ignored.")
        cloud_xyz, cloud_t = cloud_xyz[keep], cloud_t[keep]
    after_end = int(np.count_nonzero(cloud_t > t_last))

    report("Generating pseudostations")
    unit = np.ones(3)  # coordinates are already metres
    indices = spatial_step_downsampling(track_xyz, unit, step_meters)
    survey = process_cloud_to_therion(
        cloud_xyz,
        cloud_t,
        track_xyz[indices],
        track_t[indices],
        unit,
        survey_name,
        progress=report,
    )

    records = list(survey.centerline_records)
    for shots in survey.wall_records.values():
        records.extend(shots)
    if any("nan" in r or "inf" in r for r in records):
        raise Las2TherionError("The calculation produced non-finite measurements.")

    report("Saving the Therion file")
    path = survey.save(output_path)

    values = np.array([r.split()[2:] for r in records], dtype=np.float64).reshape(-1, 3)
    wall_shots = sum(len(s) for s in survey.wall_records.values())
    return {
        "output_path": path,
        "cloud_points": int(len(keep)),
        "cloud_points_before_trajectory": early,
        "cloud_points_after_trajectory": after_end,
        "trajectory_points": int(len(track_xyz)),
        "stations": len(indices),
        "legs": len(survey.centerline_records),
        "wall_shots": int(wall_shots),
        "stations_without_wall_shots": len(indices) - sum(bool(s) for s in survey.wall_records.values()),
        "max_length_m": float(values[:, 0].max()) if len(values) else 0.0,
        "min_clino": float(values[:, 2].min()) if len(values) else 0.0,
        "max_clino": float(values[:, 2].max()) if len(values) else 0.0,
        "warnings": warnings,
    }

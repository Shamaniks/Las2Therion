"""LAS files in, Therion survey out. Orchestration only, no GUI code.

Subsampling and survey generation are done by the `las2therion` backend.

Command line:  python -m las2therion_standalone.pipeline --config config.yaml
"""
import argparse
import os
import sys
import traceback

import laspy
import numpy as np

from las2therion import Las2TherionError, build_survey, step_subsample, voxel_subsample

from . import config


# Points decompressed at a time. lazrs holds Python's global lock during a read, so
# reading a whole file in one call would freeze the window.
READ_BLOCK = 200_000


def read_las(path: str, label: str):
    """Return global XYZ in metres, (N, 3), and the stored GPS Time, (N,)."""
    if not os.path.isfile(path):
        raise config.ConfigError(f"{label} file not found: '{path}'")
    try:
        with laspy.open(path) as reader:
            if "gps_time" not in reader.header.point_format.dimension_names:
                raise config.ConfigError(f"{label} file '{path}' has no GPS Time field.")
            count = reader.header.point_count
            xyz = np.empty((count, 3), dtype=np.float64)
            time = np.empty(count, dtype=np.float64)
            done = 0
            for points in reader.chunk_iterator(READ_BLOCK):
                end = done + len(points)
                for axis, values in enumerate((points.x, points.y, points.z)):
                    xyz[done:end, axis] = values
                time[done:end] = points.gps_time
                done = end
    except (config.ConfigError, MemoryError):
        raise
    except Exception as error:  # laspy and lazrs raise unrelated types
        raise config.ConfigError(f"Cannot read {label.lower()} file '{path}': {error}") from error
    if done != count:
        raise config.ConfigError(
            f"{label} file '{path}' is incomplete: {done:,} of {count:,} points."
        )
    return xyz, time


def run_pipeline(cfg: dict, output_path: str | None = None, log=print) -> dict:
    """Run the whole export and return the statistics of the backend.

    cfg: configuration mapping; missing values come from config.DEFAULTS.
    output_path: the .th file; by default therion_files/<survey_name>.th.
    log: called with one line of text at a time.
    """
    cfg = config.merge(config.DEFAULTS, cfg)
    ingestion, therion = cfg["ingestion"], cfg["therion"]

    # Everything that can be checked is checked before the long work starts.
    if ingestion["mode"] != "single_file":
        raise config.ConfigError(
            f"ingestion.mode '{ingestion['mode']}' is not supported: only 'single_file'."
        )
    cloud_path = config.resolve_path(ingestion["cloud_path"])
    track_path = config.resolve_path(ingestion["track_path"])
    if not cloud_path:
        raise config.ConfigError("No measurement cloud selected.")
    if not track_path:
        raise config.ConfigError("No trajectory selected.")
    survey_name = config.check_survey_name(therion["survey_name"])
    step = config.positive_number(therion["step_meters"], "Step")
    cumulative = therion["cumulative_step"]
    if not isinstance(cumulative, bool):
        raise config.ConfigError("therion.cumulative_step must be true or false.")
    voxel = None
    if cfg["pipeline"]["downsampling"]:
        voxel = config.positive_number(cfg["downsampling"]["voxel_size"], "Voxel size")

    output_path = os.path.abspath(
        output_path or config.resolve_path(os.path.join("therion_files", survey_name + ".th"))
    )
    for source in (cloud_path, track_path):
        if os.path.exists(output_path) and os.path.samefile(output_path, source):
            raise config.ConfigError("The output file must not be one of the input files.")

    log(f"Reading measurement cloud: {cloud_path}")
    cloud_xyz, cloud_time = read_las(cloud_path, "Measurement cloud")
    log(f"  {len(cloud_xyz):,} points")
    log(f"Reading trajectory: {track_path}")
    track_xyz, track_time = read_las(track_path, "Trajectory")
    log(f"  {len(track_xyz):,} points")

    if voxel is None:
        log("Voxel subsampling is off (pipeline.downsampling: false).")
    else:
        keep = voxel_subsample(cloud_xyz, voxel)
        cloud_xyz, cloud_time = cloud_xyz[keep], cloud_time[keep]
        log(f"Voxel subsampling ({voxel:g} m): {len(keep):,} points")

    keep = step_subsample(track_xyz, step, cumulative=cumulative)
    track_xyz, track_time = track_xyz[keep], track_time[keep]
    mode = "cumulative path distance" if cumulative else "straight-line distance"
    log(f"Step subsampling ({step:g} m, {mode}): {len(keep):,} stations")

    stages = set()

    def progress(stage, done, total):
        if stage not in stages:  # once per stage, not once per station
            stages.add(stage)
            log(f"{stage}...")

    stats = build_survey(
        cloud_xyz, cloud_time, track_xyz, track_time,
        survey_name=survey_name, output_path=output_path, progress=progress,
    )
    for warning in stats["warnings"]:
        log(f"WARNING: {warning}")
    log(f"Stations: {stats['stations']:,}, legs: {stats['legs']:,}, "
        f"wall shots: {stats['wall_shots']:,}")
    log(f"Saved: {stats['output_path']}")
    return stats


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description="Convert a LAS/LAZ cloud and trajectory to Therion.")
    parser.add_argument("--config", default=os.path.join(config.base_dir(), "config.yaml"))
    parser.add_argument("--cloud", help="override ingestion.cloud_path")
    parser.add_argument("--track", help="override ingestion.track_path")
    parser.add_argument("--output", help="the .th file to write")
    args = parser.parse_args(argv)

    def log(line):
        if sys.stdout:  # None in a packaged windowed executable
            print(line, flush=True)

    try:
        cfg = config.merge(config.DEFAULTS, config.load(args.config))
        if args.cloud:
            cfg["ingestion"]["cloud_path"] = args.cloud
        if args.track:
            cfg["ingestion"]["track_path"] = args.track
        run_pipeline(cfg, args.output, log)
    except (config.ConfigError, Las2TherionError, OSError) as error:
        log(f"ERROR: {error}")
        return 1
    except Exception:  # must not reach PyInstaller's blocking error window
        log(traceback.format_exc())
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

"""YAML configuration: loading, saving and validation. No GUI code.

The schema is the one of heetei-recon's config.yaml. Keys that the standalone
application does not use are kept as they are when a file is loaded and saved.
"""
import copy
import math
import os
import re
import sys

import yaml

from las2therion.api import SURVEY_NAME_PATTERN

DEFAULTS = {
    "pipeline": {"downsampling": True},
    "ingestion": {"mode": "single_file", "cloud_path": None, "track_path": None},
    "downsampling": {"voxel_size": 0.1},
    "therion": {"step_meters": 5.0, "cumulative_step": False, "survey_name": "survey"},
}

# References to input data: left out of a parameters file.
INPUT_KEYS = ("cloud_path", "track_path", "session_dir")


class ConfigError(Exception):
    """A configuration problem that the user can fix."""


def base_dir() -> str:
    """Folder of the executable when packaged, otherwise the folder of gui.py."""
    if getattr(sys, "frozen", False):
        return os.path.dirname(sys.executable)
    return os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def resolve_path(path):
    """A relative path is relative to base_dir(). An empty path gives None."""
    if not path:
        return None
    path = os.path.expanduser(str(path))
    return path if os.path.isabs(path) else os.path.join(base_dir(), path)


def shorten_path(path: str) -> str:
    """Relative to base_dir() for files inside it, otherwise unchanged."""
    try:
        relative = os.path.relpath(path, base_dir())
    except ValueError:  # another Windows drive
        return path
    outside = relative == os.pardir or relative.startswith(os.pardir + os.sep)
    return path if outside else relative


def merge(base: dict, top: dict) -> dict:
    """A copy of `base` with the values of `top` laid over it, section by section."""
    result = copy.deepcopy(base)
    for key, value in top.items():
        if isinstance(value, dict) and isinstance(result.get(key), dict):
            result[key] = merge(result[key], value)
        else:
            result[key] = copy.deepcopy(value)
    return result


def load(path: str) -> dict:
    """Read a YAML file and return exactly what it contains."""
    try:
        with open(path, "r", encoding="utf-8") as stream:
            data = yaml.safe_load(stream)
    except (OSError, UnicodeDecodeError, yaml.YAMLError) as error:
        raise ConfigError(f"Cannot read '{path}': {error}") from error
    if not isinstance(data, dict):
        raise ConfigError(f"'{path}' is not a YAML mapping.")
    for section in DEFAULTS:
        if section in data and not isinstance(data[section], dict):
            raise ConfigError(f"'{path}': section '{section}' must be a mapping.")
    if not isinstance(data.get("therion", {}).get("cumulative_step", False), bool):
        raise ConfigError(f"'{path}': therion.cumulative_step must be true or false.")
    return data


def without_inputs(cfg: dict) -> dict:
    result = copy.deepcopy(cfg)
    for key in INPUT_KEYS:
        result.get("ingestion", {}).pop(key, None)
    return result


def save(path: str, cfg: dict) -> None:
    """Write atomically, so that a failed save leaves an existing file intact."""
    temporary = path + ".tmp"
    try:
        with open(temporary, "w", encoding="utf-8") as stream:
            yaml.safe_dump(cfg, stream, allow_unicode=True, sort_keys=False)
        os.replace(temporary, path)
    except (OSError, yaml.YAMLError) as error:
        if os.path.isfile(temporary):
            os.remove(temporary)
        raise ConfigError(f"Cannot save '{path}': {error}") from error


def positive_number(value, name: str) -> float:
    try:
        number = float(str(value).strip().replace(",", "."))
    except ValueError:
        raise ConfigError(f"{name} must be a number, got '{value}'.") from None
    if not (math.isfinite(number) and number > 0):
        raise ConfigError(f"{name} must be greater than zero.")
    return number


def check_survey_name(name) -> str:
    name = str(name or "").strip()
    if not re.fullmatch(SURVEY_NAME_PATTERN, name):
        raise ConfigError(
            "Survey name may contain only Latin letters, digits, '_', '-' and '.', "
            "and may not start with '-' or '.'."
        )
    return name

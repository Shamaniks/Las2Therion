"""Small check that the plugin can run code and use NumPy in the Runtime's interpreter."""
import platform
import sys

import numpy as np


def run() -> str:
    values = np.arange(12, dtype=np.float64).reshape(4, 3)
    if values.sum(axis=0).tolist() != [18.0, 22.0, 26.0]:
        raise RuntimeError("NumPy self-test returned a wrong result")
    return (
        f"Python {platform.python_version()} (prefix: {sys.prefix})\n"
        f"NumPy {np.__version__} ({np.__file__})"
    )


def check_environment() -> str:
    """Fail early, with advice, if a dependency is missing from the Runtime's environment."""
    for name in ("numpy", "scipy.spatial"):
        try:
            __import__(name)
        except ImportError as error:
            package = name.split(".")[0]
            raise RuntimeError(
                f"{package} is not available to Python Runtime (prefix: {sys.prefix}): {error}. "
                f"Install {package} into that environment and restart CloudCompare."
            ) from error
    import scipy

    return f"NumPy {np.__version__}, SciPy {scipy.__version__}"

"""Run the pipeline in a worker thread and report through a queue. No GUI code."""
import queue
import threading
import traceback

from las2therion import Las2TherionError

from .config import ConfigError
from .pipeline import run_pipeline


class PipelineRunner:
    """`events` receives ("log", text) and finally ("done", stats) or ("error", text)."""

    def __init__(self):
        self.events = queue.Queue()
        self._thread = None

    @property
    def running(self) -> bool:
        return self._thread is not None and self._thread.is_alive()

    def start(self, cfg: dict, output_path: str) -> None:
        assert not self.running
        self._thread = threading.Thread(target=self._work, args=(cfg, output_path), daemon=True)
        self._thread.start()

    def _work(self, cfg, output_path):
        log = lambda line: self.events.put(("log", line))
        try:
            stats = run_pipeline(cfg, output_path, log)
        except (ConfigError, Las2TherionError, OSError) as error:
            self.events.put(("error", str(error)))
        except MemoryError:
            self.events.put(("error", "Not enough memory for these input files."))
        except BaseException as error:  # the window must always learn the outcome
            log(traceback.format_exc())
            self.events.put(("error", f"{type(error).__name__}: {error}"))
        else:
            self.events.put(("done", stats))

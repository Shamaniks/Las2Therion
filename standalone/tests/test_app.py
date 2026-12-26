"""Window behaviour. Needs a display (on Linux: xvfb-run)."""
import time
import tkinter as tk

import pytest

from las2therion_standalone import app as module
from las2therion_standalone import config


@pytest.fixture
def app(tmp_path, monkeypatch):
    try:
        root = tk.Tk()
    except tk.TclError:
        pytest.skip("no display")
    monkeypatch.setattr(config, "base_dir", lambda: str(tmp_path))
    shown = []
    for name in ("showerror", "showinfo"):
        monkeypatch.setattr(module.messagebox, name,
                            lambda title, message, **kw: shown.append((title, message)))
    window = module.App(root)
    window.shown = shown
    yield window
    if root.tk.call("info", "commands", "."):
        root.destroy()


def save_to(monkeypatch, path):
    monkeypatch.setattr(module.filedialog, "asksaveasfilename", lambda **kw: str(path))


def alive(window):
    try:
        return bool(window.root.winfo_exists())
    except tk.TclError:
        return False


def fill(window, scene):
    window.vars["cloud"].set(scene["ingestion"]["cloud_path"])
    window.vars["track"].set(scene["ingestion"]["track_path"])


def wait(window):
    end = time.time() + 30
    while str(window.run_button["state"]) == "disabled":
        assert time.time() < end
        window.root.update()
        time.sleep(0.02)


@pytest.mark.parametrize("save, has_paths", [("save_config", True), ("save_parameters", False)])
def test_dirty_state_and_both_saves(app, scene, tmp_path, monkeypatch, save, has_paths):
    assert not app.dirty and app.root.title() == "Las2Therion"
    assert app.vars["cumulative"].get() is False
    fill(app, scene)
    assert app.root.title() == "Las2Therion *"
    save_to(monkeypatch, tmp_path / "out.yaml")
    assert getattr(app, save)()
    assert not app.dirty and app.root.title() == "Las2Therion"
    saved = config.load(str(tmp_path / "out.yaml"))
    assert ("cloud_path" in saved["ingestion"]) is has_paths
    assert saved["therion"]["cumulative_step"] is False
    app.vars["cumulative"].set(True)
    assert app.dirty


def test_loading_parameters_keeps_the_paths(app, scene, tmp_path, monkeypatch):
    save_to(monkeypatch, tmp_path / "p.yaml")
    app.vars["voxel"].set("0,25")
    assert app.save_parameters()
    fill(app, scene)
    app.vars["voxel"].set("1")
    app.load_file(str(tmp_path / "p.yaml"))
    assert app.vars["voxel"].get() == "0.25" and app.vars["cloud"].get().endswith("cloud.laz")
    assert app.dirty  # the paths are still unsaved


def test_run_keeps_dirty_writes_output_and_no_yaml(app, scene, tmp_path):
    fill(app, scene)
    app.output.set(str(tmp_path / "chosen.th"))
    app.run()
    wait(app)
    assert (tmp_path / "chosen.th").is_file() and app.dirty
    assert not list(tmp_path.glob("*.yaml"))
    assert app.shown[-1][0] == "Completed"


def test_run_again_after_a_failure(app, scene, tmp_path):
    fill(app, scene)
    app.output.set(str(tmp_path / "a.th"))
    app.vars["cloud"].set("missing.laz")
    app.run()
    wait(app)
    assert app.shown[-1][0] == "Processing failed"
    assert "not found" in app.log_area.get("1.0", "end")
    fill(app, scene)
    app.run()
    wait(app)
    assert (tmp_path / "a.th").is_file()
    app.clear_log()
    assert app.log_area.get("1.0", "end").strip() == ""


@pytest.mark.parametrize("choice, closed", [("cancel", False), ("discard", True), ("save", True)])
def test_close(app, tmp_path, monkeypatch, choice, closed):
    app.vars["survey"].set("other")
    monkeypatch.setattr(app, "ask_unsaved", lambda: choice)
    save_to(monkeypatch, tmp_path / "c.yaml")
    app.close()
    assert alive(app) is not closed
    assert (tmp_path / "c.yaml").is_file() is (choice == "save")


@pytest.mark.parametrize("target", ["", "no such folder/c.yaml"])  # dialog cancelled, write error
def test_failed_save_does_not_close(app, tmp_path, monkeypatch, target):
    app.vars["survey"].set("other")
    monkeypatch.setattr(app, "ask_unsaved", lambda: "save")
    save_to(monkeypatch, tmp_path / target if target else "")
    app.close()
    assert alive(app) and app.dirty


@pytest.mark.parametrize("button, expected", [(0, "save"), (1, "discard"), (2, "cancel")])
def test_unsaved_dialog_buttons(app, button, expected):
    def press():
        dialog = [w for w in app.root.winfo_children() if isinstance(w, tk.Toplevel)]
        if not dialog:
            app.root.after(50, press)
            return
        dialog[0].winfo_children()[1].winfo_children()[button].invoke()

    app.root.after(50, press)
    assert app.ask_unsaved() == expected

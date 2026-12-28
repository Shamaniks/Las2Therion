"""Tkinter window: collects input, saves configuration and starts the runner."""
import copy
import os
import queue
import tkinter as tk
from tkinter import filedialog, font, messagebox, scrolledtext, ttk

from . import config
from .runner import PipelineRunner

TITLE = "Las2Therion"
LAS_TYPES = [("LAS/LAZ files", "*.las *.laz *.LAS *.LAZ"), ("All files", "*.*")]
YAML_TYPES = [("YAML files", "*.yaml *.yml"), ("All files", "*.*")]
TH_TYPES = [("Therion files", "*.th"), ("All files", "*.*")]

# Field name -> place in the configuration.
FIELDS = {
    "cloud": ("ingestion", "cloud_path"),
    "track": ("ingestion", "track_path"),
    "voxel": ("downsampling", "voxel_size"),
    "step": ("therion", "step_meters"),
    "cumulative": ("therion", "cumulative_step"),
    "survey": ("therion", "survey_name"),
}


class App:
    def __init__(self, root: tk.Tk):
        self.root = root
        self.runner = PipelineRunner()
        self.data = copy.deepcopy(config.DEFAULTS)  # includes keys that have no widget
        self.dirty = False
        self._filling = False

        self.vars = {name: tk.StringVar(root) for name in FIELDS}
        self.vars["cumulative"] = tk.BooleanVar(root)
        self.output = tk.StringVar(root)  # where to write; not part of the configuration
        self._build()
        self._fill(self.data)
        for var in self.vars.values():
            var.trace_add("write", self._changed)
        self._update_title()
        self._load_default()

        root.protocol("WM_DELETE_WINDOW", self.close)
        root.after(100, self._poll)

    # ── Layout ────────────────────────────────────────────────────────────────

    def _build(self):
        self.root.minsize(640, 540)
        self.root.columnconfigure(0, weight=1)
        self.root.rowconfigure(3, weight=1)

        files_input = ttk.LabelFrame(self.root, text="Input", padding=8)
        files_input.grid(row=0, column=0, sticky="ew", padx=10, pady=(10, 4))
        files_input.columnconfigure(1, weight=1)
        self._file_row(files_input, 0, "Measurement cloud", self.vars["cloud"], lambda: self._browse("cloud"))
        self._file_row(files_input, 1, "Trajectory", self.vars["track"], lambda: self._browse("track"))

        files_output = ttk.LabelFrame(self.root, text="Output", padding=8)
        files_output.grid(row=1, column=0, sticky="ew", padx=10, pady=(10, 4))
        files_output.columnconfigure(1, weight=1)
        ttk.Label(files_output, text="Survey name", width=20).grid(row=0, column=0, sticky="w", pady=2)
        ttk.Entry(files_output, textvariable=self.vars["survey"], width=30).grid(
            row=0, column=1, sticky="w", pady=2)
        self._file_row(files_output, 1, "Output .th file", self.output, self._choose_output,
                       button="Save as…", state="readonly")

        processing = ttk.LabelFrame(self.root, text="Processing", padding=8)
        processing.grid(row=2, column=0, sticky="ew", padx=10, pady=4)
        for row, (name, label) in enumerate(
            (("voxel", "Voxel size, m"), ("step", "Step, m"),)
        ):
            ttk.Label(processing, text=label, width=20).grid(row=row, column=0, sticky="w", pady=2)
            ttk.Entry(processing, textvariable=self.vars[name], width=30).grid(
                row=row, column=1, sticky="w", pady=2)
        ttk.Checkbutton(
            processing, text="Use cumulative path distance", variable=self.vars["cumulative"]
        ).grid(row=1, column=2, sticky="w", padx=10)

        actions = ttk.Frame(self.root)
        actions.grid(row=2, column=0, sticky="ew", padx=10, pady=4)
        for text, command in (
            ("Load…", self.load_dialog),
            ("Save Config…", self.save_config),
        ):
            ttk.Button(actions, text=text, command=command).pack(side="left", padx=(0, 6))
        style = ttk.Style(self.root)
        self.run_font = font.nametofont("TkDefaultFont", root=self.root).copy()
        self.run_font.configure(weight="bold")
        style.configure("Run.TButton", font=self.run_font, padding=(30, 6))
        self.run_button = ttk.Button(actions, text="Run", style="Run.TButton", command=self.run)
        self.run_button.pack(side="right")

        log = ttk.LabelFrame(self.root, text="Execution log", padding=5)
        log.grid(row=3, column=0, sticky="nsew", padx=10, pady=(4, 10))
        ttk.Button(log, text="Clear log", command=self.clear_log).pack(side="bottom", anchor="e")
        self.log_area = scrolledtext.ScrolledText(log, height=12, wrap="word", font="TkFixedFont")
        self.log_area.pack(fill="both", expand=True, pady=(0, 4))
        self._make_read_only(self.log_area)

    def _file_row(self, parent, row, label, var, command, button="Browse…", state="normal"):
        ttk.Label(parent, text=label, width=20).grid(row=row, column=0, sticky="w", pady=2)
        ttk.Entry(parent, textvariable=var, state=state).grid(row=row, column=1, sticky="ew", pady=2)
        ttk.Button(parent, text=button, command=command).grid(row=row, column=2, padx=(6, 0))

    def _make_read_only(self, text):
        """Typing and pasting are blocked; selecting and copying still work."""
        def on_key(event):
            if event.state & (0x4 | 0x8) and event.keysym.lower() in ("c", "a", "insert"):
                return None  # Ctrl (or Command on macOS) shortcuts
            if event.keysym in ("Left", "Right", "Up", "Down", "Home", "End", "Prior", "Next", "Tab"):
                return None
            return "break"

        text.bind("<Key>", on_key)
        for virtual in ("<<Paste>>", "<<Cut>>", "<<PasteSelection>>", "<<Clear>>"):
            text.bind(virtual, lambda event: "break")
        menu = tk.Menu(text, tearoff=0)
        menu.add_command(label="Copy", command=lambda: text.event_generate("<<Copy>>"))
        menu.add_command(label="Select all", command=lambda: text.tag_add("sel", "1.0", "end-1c"))

        def popup(event):
            text.focus_set()
            menu.tk_popup(event.x_root, event.y_root)

        text.bind("<Button-3>", popup)

    # ── Log ───────────────────────────────────────────────────────────────────

    def log(self, line: str):
        at_end = self.log_area.yview()[1] >= 0.999  # do not pull the user away from older lines
        self.log_area.insert("end", line.rstrip("\n") + "\n")
        if at_end:
            self.log_area.see("end")

    def clear_log(self):
        self.log_area.delete("1.0", "end")

    # ── State ─────────────────────────────────────────────────────────────────

    def _changed(self, *_):
        if not self._filling:
            self._set_dirty(True)

    def _set_dirty(self, dirty: bool):
        self.dirty = dirty
        self._update_title()

    def _update_title(self):
        self.root.title(TITLE + (" *" if self.dirty else ""))

    def _fill(self, cfg: dict):
        self._filling = True
        try:
            for name, (section, key) in FIELDS.items():
                value = cfg.get(section, {}).get(key)
                if name == "cumulative":
                    self.vars[name].set(value is True)
                else:
                    self.vars[name].set("" if value is None else str(value))
        finally:
            self._filling = False

    def _collect(self) -> dict:
        """The configuration as shown. Raises ConfigError for an unusable number."""
        cfg = copy.deepcopy(self.data)
        values = {name: var.get() for name, var in self.vars.items()}
        for name in ("cloud", "track"):
            values[name] = values[name].strip().strip('"') or None  # Explorer's "Copy as path"
        values["voxel"] = config.positive_number(values["voxel"], "Voxel size")
        values["step"] = config.positive_number(values["step"], "Step")
        values["survey"] = values["survey"].strip()
        for name, (section, key) in FIELDS.items():
            cfg.setdefault(section, {})[key] = values[name]
        return cfg

    # ── File dialogs ──────────────────────────────────────────────────────────

    def _initial_dir(self, *paths) -> str:
        for path in paths:
            folder = os.path.dirname(config.resolve_path(path.strip()) or "")
            if os.path.isdir(folder):
                return folder
        return config.base_dir()

    def _browse(self, name: str):
        path = filedialog.askopenfilename(
            parent=self.root, filetypes=LAS_TYPES,
            initialdir=self._initial_dir(self.vars[name].get(), self.vars["cloud"].get()))
        if path:
            self.vars[name].set(config.shorten_path(os.path.normpath(path)))

    def _choose_output(self) -> bool:
        path = filedialog.asksaveasfilename(
            parent=self.root, filetypes=TH_TYPES, defaultextension=".th",
            initialfile=(self.vars["survey"].get().strip() or "survey") + ".th",
            initialdir=self._initial_dir(self.output.get(), self.vars["cloud"].get()))
        if not path:
            return False
        self.output.set(os.path.normpath(path))
        return True

    # ── Configuration ─────────────────────────────────────────────────────────

    def _load_default(self):
        path = os.path.join(config.base_dir(), "config.yaml")
        if os.path.isfile(path):
            self.load_file(path)

    def load_dialog(self):
        if self.dirty and not messagebox.askokcancel(
            "Unsaved Changes", "Loading a file replaces your unsaved changes. Continue?",
            parent=self.root,
        ):
            return
        path = filedialog.askopenfilename(
            parent=self.root, filetypes=YAML_TYPES, initialdir=config.base_dir())
        if path:
            self.load_file(path)

    def load_file(self, path: str):
        """A file without input paths (parameters) keeps the paths now on screen."""
        try:
            loaded = config.load(path)
        except config.ConfigError as error:
            self._error("Cannot load", str(error))
            return
        ingestion = loaded.get("ingestion", {})
        has_inputs = "cloud_path" in ingestion or "track_path" in ingestion
        data = config.merge(config.DEFAULTS, loaded)
        if not has_inputs:
            for name in ("cloud", "track"):
                section, key = FIELDS[name]
                data[section][key] = self.vars[name].get() or None
        self.data = data
        self._fill(data)
        if has_inputs:  # the window now shows exactly this file
            self._set_dirty(False)
        self.log(f"Loaded {path}")

    def save_config(self) -> bool:
        return self._save("Save Config", "config.yaml", lambda cfg: cfg)

    def _save(self, title, filename, select) -> bool:
        try:
            cfg = self._collect()
        except config.ConfigError as error:
            self._error("Cannot save", str(error))
            return False
        path = filedialog.asksaveasfilename(
            parent=self.root, title=title, filetypes=YAML_TYPES, defaultextension=".yaml",
            initialdir=config.base_dir(), initialfile=filename)
        if not path:
            return False
        try:
            config.save(path, select(cfg))
        except config.ConfigError as error:
            self._error("Cannot save", str(error))
            return False
        self.data = cfg
        self._set_dirty(False)
        self.log(f"Saved {path}")
        return True

    # ── Execution ─────────────────────────────────────────────────────────────

    def run(self):
        if self.runner.running:
            return
        try:
            cfg = self._collect()
            config.check_survey_name(cfg["therion"]["survey_name"])
        except config.ConfigError as error:
            self._error("Check the input", str(error))
            return
        if not self.output.get() and not self._choose_output():
            return
        self.run_button.configure(state="disabled", text="Running…")
        self.log("=== Run started ===")
        self.runner.start(cfg, self.output.get())

    def _poll(self):
        outcome = None
        try:
            for _ in range(200):  # bounded, so that a flood cannot stall the window
                kind, value = self.runner.events.get_nowait()
                if kind == "log":
                    self.log(value)
                else:
                    outcome = (kind, value)
        except queue.Empty:
            pass
        self.root.after(100, self._poll)  # before any dialog, which would block here
        if outcome:
            self._finished(*outcome)

    def _finished(self, kind, value):
        self.run_button.configure(state="normal", text="Run")
        if kind == "error":
            self.log(f"ERROR: {value}")
            self._error("Processing failed", value)
        else:
            self.log("=== Run finished ===")
            messagebox.showinfo(
                "Completed", f"Survey saved to:\n{value['output_path']}", parent=self.root)

    def _error(self, title, message):
        messagebox.showerror(title, message, parent=self.root)

    # ── Closing ───────────────────────────────────────────────────────────────

    def close(self):
        if self.runner.running and not messagebox.askokcancel(
            "Processing is running", "Quit and abandon the current run?", parent=self.root
        ):
            return
        if self.dirty:
            choice = self.ask_unsaved()
            if choice == "cancel" or (choice == "save" and not self.save_config()):
                return
        self.root.destroy()

    def ask_unsaved(self) -> str:
        """Return "save", "discard" or "cancel"."""
        dialog = tk.Toplevel(self.root)
        dialog.title("Unsaved Changes")
        dialog.resizable(False, False)
        dialog.transient(self.root)
        choice = tk.StringVar(dialog, "cancel")

        def pick(value):
            choice.set(value)
            dialog.destroy()

        ttk.Label(
            dialog, padding=16, wraplength=360,
            text="You have unsaved changes. Do you want to save them before closing?",
        ).pack()
        buttons = ttk.Frame(dialog, padding=(16, 0, 16, 12))
        buttons.pack(anchor="e")
        for value in ("save", "discard", "cancel"):
            button = ttk.Button(buttons, text=value.title(), command=lambda v=value: pick(v))
            button.pack(side="left", padx=(6, 0))
            if value == "save":
                button.focus_set()
        dialog.bind("<Escape>", lambda event: pick("cancel"))
        dialog.bind("<Return>", lambda event: event.widget.event_generate("<space>"))
        dialog.protocol("WM_DELETE_WINDOW", lambda: pick("cancel"))
        dialog.wait_visibility()
        dialog.grab_set()
        dialog.wait_window()
        return choice.get()


def main():
    root = tk.Tk()
    App(root)
    root.mainloop()

"""Entry point. Without arguments it opens the window, with arguments it runs the pipeline.

    python gui.py
    python gui.py --config config.yaml --output cave.th
"""
import sys


def main() -> int:
    if sys.argv[1:] == ["--check-gui"]:  # used by CI on the packaged application
        import tkinter

        from las2therion_standalone.app import App

        root = tkinter.Tk()
        root.withdraw()
        App(root)
        root.update()
        root.destroy()
        return 0
    if sys.argv[1:]:
        from las2therion_standalone.pipeline import main as run

        return run(sys.argv[1:])
    from las2therion_standalone.app import main as window

    window()
    return 0


if __name__ == "__main__":
    sys.exit(main())

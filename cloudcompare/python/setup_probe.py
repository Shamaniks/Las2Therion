"""Questions setup_env.ps1 asks an interpreter.

usage: python setup_probe.py info
       python setup_probe.py verify <requirements.txt>
"""
import json
import os
import sys


def info():
    result = {"version": "%d.%d.%d" % sys.version_info[:3], "executable": "", "problem": ""}
    try:
        import struct
        import sysconfig

        base = getattr(sys, "_base_executable", None) or sys.executable
        result["executable"] = base
        prefix = getattr(sys, "base_prefix", sys.prefix).lower()
        if sys.version_info[:2] != (3, 13):
            result["problem"] = "not Python 3.13"
        elif struct.calcsize("P") != 8 or sysconfig.get_platform() == "win-arm64":
            result["problem"] = "not an x64 build"
        elif sysconfig.get_config_var("Py_GIL_DISABLED"):
            result["problem"] = "free-threaded build"
        elif "\\windowsapps\\" in prefix:
            # Store Python redirects writes under %LOCALAPPDATA% to a private folder.
            result["problem"] = "Microsoft Store build"
        elif "\\cloudcompare" in prefix:
            result["problem"] = "belongs to CloudCompare"
        else:
            import ensurepip, ssl, venv  # noqa: F401
    except Exception as error:
        result["problem"] = str(error)
    print(json.dumps(result))


def verify(requirements):
    from importlib import metadata

    if sys.version_info[:2] != (3, 13):
        sys.exit("The environment does not use Python 3.13.")
    with open(requirements, encoding="utf-8-sig") as stream:
        for line in stream:
            name, pinned, version = line.split("#")[0].strip().partition("==")
            if not name:
                continue
            try:
                found = metadata.version(name.strip())
            except metadata.PackageNotFoundError:
                sys.exit("%s is not installed." % name)
            if pinned and found != version.strip():
                sys.exit("%s %s is installed, %s is required." % (name, found, version.strip()))

    # The same import checks the plugin's self-test uses.
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    try:
        from las2therion_cloudcompare.selftest import check_environment

        print(check_environment())
        import las2therion_cloudcompare.bridge  # noqa: F401
    except Exception as error:
        sys.exit("Import check failed: %s" % error)


if __name__ == "__main__":
    if sys.argv[1:2] == ["verify"]:
        verify(sys.argv[2])
    else:
        info()

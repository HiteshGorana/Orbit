"""Run the checkout's Local bundle without touching installed channels."""
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time

from release import BUILD, LOCAL, build_app, output, run

APP = (BUILD / "Orbit Local.app").absolute()
LOG = BUILD / "local.log"


def managers():
    executable = str(APP / "Contents/MacOS/Orbit")
    for line in output("ps", "-wwaxo", "pid=,command=").splitlines():
        fields = line.split(None, 1)
        if len(fields) == 2 and fields[1] == executable:
            yield int(fields[0])


def stop():
    for pid in managers():
        try:
            os.kill(pid, signal.SIGTERM)
        except ProcessLookupError:
            continue
    for _ in range(100):
        if not list(managers()):
            return
        time.sleep(.1)
    raise RuntimeError("Orbit Local did not quit. Close it manually before retrying.")


def restart():
    BUILD.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=BUILD) as stage:
        app = build_app(Path(stage), LOCAL, "1", os.environ["SIGN_IDENTITY"])
        stop()
        previous = Path(stage) / "previous.app"
        if APP.exists():
            APP.rename(previous)
        try:
            app.rename(APP)
        except OSError:
            if previous.exists():
                previous.rename(APP)
            raise
    run("open", "--stderr", LOG.absolute(), APP)


def snapshot():
    files = [Path(name) for name in ("Makefile", "Info.plist", "LICENSE", "scripts/release.py")]
    for root in ("src", "resources", "vendor"):
        files.extend(Path(root).rglob("*"))
    return {path: path.stat().st_mtime_ns for path in files if path.is_file()}


def watch():
    previous = None
    while True:
        current = snapshot()
        if current != previous:
            previous = current
            try:
                restart()
                print("Watching Orbit Local. Press Ctrl+C to stop watching.", flush=True)
            except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
                print(f"Local rebuild failed. Waiting for edits. {error}", file=sys.stderr)
        time.sleep(.75)


if __name__ == "__main__":
    action = sys.argv[1]
    if action == "watch":
        try:
            watch()
        except KeyboardInterrupt:
            pass
    elif action in ("dev", "restart"):
        restart()
    elif action in ("stop", "reset-local"):
        stop()
        if action == "reset-local":
            if subprocess.run(["defaults", "read", LOCAL.identifier], stdout=subprocess.DEVNULL,
                              stderr=subprocess.DEVNULL).returncode == 0:
                run("defaults", "delete", LOCAL.identifier)
    else:
        raise SystemExit("Unknown Local action")

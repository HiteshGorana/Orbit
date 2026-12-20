"""Run the checkout's Local bundle without touching installed channels."""
import fcntl
import os
from pathlib import Path
import plistlib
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
    with (BUILD / "local-build.lock").open("w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        failed = BUILD / "local-build.failed"
        try:
            replace_app()
        except Exception:
            failed.touch()
            raise
        failed.unlink(missing_ok=True)


def replace_app():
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


def watch(menu=False):
    BUILD.mkdir(exist_ok=True)
    with (BUILD / "local-watch.lock").open("w") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            print("Orbit Local is already watching this checkout.")
            return
        stop_file = BUILD / "local-watch.stop"
        stop_file.unlink(missing_ok=True)
        try:
            watch_changes(menu, stop_file)
        finally:
            stop_file.unlink(missing_ok=True)


def watch_changes(menu, stop_file):
    # The menu starts watching an already running app. Terminal watch also launches it.
    previous = snapshot() if menu else None
    pid = None
    missing_since = None
    while not stop_file.exists():
        if menu:
            if pid:
                try:
                    os.kill(pid, 0)
                except ProcessLookupError:
                    pid = None
            if not pid:
                pid = next(managers(), None)
                if not pid:
                    # Allow the new manager to appear during a staged restart.
                    missing_since = missing_since or time.monotonic()
                    if time.monotonic() - missing_since >= 5:
                        return
                    time.sleep(.75)
                    continue
                missing_since = None
        current = snapshot()
        if current != previous:
            previous = current
            try:
                restart()
                print("Watching Orbit Local. Press Ctrl+C to stop watching.", flush=True)
            except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
                print(f"Local rebuild failed. Waiting for edits. {error}", file=sys.stderr)
        time.sleep(.75)


def menu_signing_identity():
    # Older Local bundles predate the saved signing override.
    with (APP / "Contents/Info.plist").open("rb") as info:
        return plistlib.load(info).get("OrbitLocalSigningIdentity") or os.environ["SIGN_IDENTITY"]


if __name__ == "__main__":
    action = sys.argv[1]
    menu = os.environ.get("ORBIT_LOCAL_MENU") == "1"
    if menu:
        os.environ["SIGN_IDENTITY"] = menu_signing_identity()
    if action == "watch":
        try:
            watch(menu=menu)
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

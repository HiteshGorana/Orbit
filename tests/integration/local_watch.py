"""Exercise the Local watcher without launching AppKit or signaling a real manager."""
from pathlib import Path
import os
import plistlib
import subprocess
import sys
import tempfile
from unittest.mock import patch

sys.path.insert(0, str(Path("scripts").resolve()))
import local


def check(root):
    app = root / "Orbit Local.app"
    binary = app / "Contents/MacOS/Orbit"
    binary.parent.mkdir(parents=True)
    info = app / "Contents/Info.plist"
    with patch.object(local, "APP", app), patch.dict(os.environ, SIGN_IDENTITY="Make identity"):
        for stored in (None, "", "-", "Custom identity"):
            data = {} if stored is None else {"OrbitLocalSigningIdentity": stored}
            info.write_bytes(plistlib.dumps(data))
            assert local.menu_signing_identity() == (stored or "Make identity")
    source = root / "dummy.c"
    source.write_text("#include <unistd.h>\nint main(void) { pause(); }\n")
    subprocess.run(["cc", source, "-o", binary], check=True)
    launches = []

    def build(stage, channel, version, identity):
        assert channel == local.LOCAL and identity == "-"
        if not launches:
            launches.append("failed")
            raise subprocess.CalledProcessError(1, "compile")
        replacement = stage / app.name
        replacement.mkdir()
        return replacement

    def edit(delay):
        if len(launches) == 1:
            assert child.poll() is None and binary.exists()
            assert (root / "local-build.failed").exists()
            source.write_text("changed")
        else:
            raise KeyboardInterrupt

    with subprocess.Popen([binary]) as child:
        try:
            with patch.multiple(local, BUILD=root, APP=app, build_app=build,
                                run=lambda *args: launches.append(args)), \
                    patch.dict(os.environ, SIGN_IDENTITY="-"), \
                    patch.object(local, "snapshot", lambda: source.read_text()), \
                    patch.object(local.time, "sleep", lambda delay: child.wait(timeout=5) if delay == .1 else edit(delay)):
                assert list(local.managers()) == [child.pid]
                try:
                    local.watch()
                except KeyboardInterrupt:
                    pass
                assert child.wait(timeout=5) == -15
                assert not (root / "local-build.failed").exists()
                assert launches == ["failed", ("open", "--stderr", local.LOG.absolute(), app)]
        finally:
            if child.poll() is None:
                child.kill()


def check_menu(root):
    edits = []
    stop = root / "local-watch.stop"

    def tick(delay):
        assert delay == .75
        if not edits:
            # A duplicate watcher must leave the first loop in charge.
            with patch.object(local, "watch_changes", side_effect=AssertionError):
                local.watch()
            edits.append("edit")
        else:
            stop.touch()

    with patch.multiple(local, BUILD=root, managers=lambda: iter([os.getpid()]),
                        snapshot=lambda: len(edits), restart=lambda: edits.append("build")), \
            patch.object(local.time, "sleep", tick):
        local.watch(menu=True)
        assert edits == ["edit", "build"] and not stop.exists()
    with patch.multiple(local, BUILD=root, managers=lambda: iter([]), restart=None), \
            patch.object(local.time, "monotonic", side_effect=[1, 2, 7]), \
            patch.object(local.time, "sleep", return_value=None):
        local.watch(menu=True)


with tempfile.TemporaryDirectory(dir="build") as temp:
    check_menu(Path(temp).resolve())
    check(Path(temp).resolve())
print("Local watcher preserved the running process on failure and restarted after an edit")

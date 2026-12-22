"""Run from the repository root with make framework-test."""
import os
import plistlib
import secrets
import signal
import subprocess as sp
import sys
import tempfile
import time

base = "build/frameworks/"
check = base + "check"
native = ["appkit", "swiftui", "webkit"]


def stop(child):
    if child.poll() is None:
        child.terminate()
        try:
            child.wait(timeout=5)
        except sp.TimeoutExpired:
            child.kill()
            child.wait()


def test(name, profile):
    env = dict(os.environ, FIXTURE_ID=secrets.token_hex(16), FIXTURE_PROFILE=profile)
    if name == "regular":
        cmd = [base + "native", name]
        with sp.Popen([check, name, "0"], env=env, stdin=sp.PIPE, stdout=sp.PIPE) as manager:
            for i in range(3):
                fixture = sp.Popen(cmd, env=env)
                try:
                    time.sleep(1.2)
                    manager.stdin.write(f"{fixture.pid}\n".encode())
                    manager.stdin.flush()
                    if manager.stdout.readline() != b"Ready\n":
                        raise RuntimeError("registration failed")
                finally:
                    if i == 2:
                        fixture.kill()
                    stop(fixture)
            manager.stdin.write(b"0\n")
            manager.stdin.flush()
            if manager.wait(timeout=10):
                raise RuntimeError("automatic cleanup failed")
        return
    if name in native:
        cmd = [base + "native", name]
    elif name == "electron":
        bundle = base + "electron/Electron.app/Contents/"
        with open(bundle + "Info.plist", "rb") as info:
            if not plistlib.load(info).get("LSUIElement"):
                raise RuntimeError("Use an accessory-mode copy of Electron")
        cmd = [bundle + "MacOS/Electron",
               "--user-data-dir=" + profile, "tests/integration/frameworks/fixture.js"]
    elif name in ("qt", "chromium"):
        env.update(QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM="1",
                   XDG_CONFIG_HOME=profile, XDG_CACHE_HOME=profile)
        cmd = [base + "qt/bin/python", "tests/integration/frameworks/qt.py", name]
    else:
        raise ValueError(name)
    fixture = sp.Popen(cmd, env=env)
    try:
        if name in ("qt", "chromium"):
            for _ in range(300):
                if fixture.poll() is not None or os.path.exists(os.path.join(profile, "ready")):
                    break
                time.sleep(0.1)
            else:
                raise RuntimeError("Qt startup timeout")
        else:
            time.sleep(2)
        if fixture.poll() is not None:
            raise RuntimeError("fixture exited")
        pid = str(fixture.pid)
        if env.get("ORBIT_SCROLL_FRAMEWORK"):
            sp.run([check, "scroll", pid], check=True, env=env, timeout=55)
            return
        run = sp.run([check, "exercise", pid], stdout=sp.PIPE, env=env, timeout=55)
        saved, marker, log = run.stdout.partition(b"Discovery\n")
        print((marker + log).decode(), flush=True)
        if run.returncode != -signal.SIGKILL or not marker:
            raise RuntimeError(f"exercise failed ({run.returncode})")
        sp.run([check, "verify", pid], input=saved, check=True, env=env, timeout=15)
        with sp.Popen([check, "terminate", pid], env=env, stdin=sp.PIPE, stdout=sp.PIPE) as manager:
            if manager.stdout.readline() != b"Terminate fixture\n":
                raise RuntimeError("termination setup failed")
            stop(fixture)
            output, _ = manager.communicate(b"x", timeout=10)
            print(output.decode(), flush=True)
            if manager.returncode:
                raise RuntimeError("termination cleanup failed")
        if b"Focus failures 0\n" not in log:
            raise RuntimeError("focus mismatch")
    finally:
        stop(fixture)


failed = []
for framework in sys.argv[1:] or native:
    print("Testing", framework, flush=True)
    with tempfile.TemporaryDirectory() as profile:
        try:
            test(framework, profile)
        except Exception as error:
            print(framework, error, flush=True)
            failed.append(framework)
if failed:
    sys.exit("Failed: " + ", ".join(failed))

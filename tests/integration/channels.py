"""Check local product identity and configuration discovery without starting either manager."""
from pathlib import Path
import os
import plistlib
import subprocess
import tempfile

BUILD = Path("build")


def check(name, identifier, config, other):
    contents = BUILD / f"{name}.app/Contents"
    info = plistlib.loads((contents / "Info.plist").read_bytes())
    assert info["CFBundleIdentifier"] == identifier and info["CFBundleName"] == name
    assert "SUFeedURL" not in info
    with tempfile.TemporaryDirectory() as home:
        env = dict(os.environ, HOME=home)
        command = [contents / "MacOS/Orbit", "--check-config"]
        (Path(home) / other).write_text("invalid = [")
        assert "defaults" in subprocess.check_output(command, env=env, text=True)
        path = Path(home) / config
        path.write_bytes(Path("tests/fixtures/example.toml").read_bytes())
        assert str(path) in subprocess.check_output(command, env=env, text=True)
    return (contents / "Resources/Orbit.icns").read_bytes()


stable = check("Orbit", "local.orbit.manager", ".aerospace.toml", ".orbit-dev.toml")
dev = check("Orbit Dev", "local.orbit.dev", ".orbit-dev.toml", ".aerospace.toml")
assert stable != dev
print("Stable and Dev identity, icons and configuration isolation passed")

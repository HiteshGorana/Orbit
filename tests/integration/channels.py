"""Check local product identity and configuration discovery without starting a manager."""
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
    if name == "Orbit Local":
        assert subprocess.check_output(["git", "rev-parse", "--short=7", "HEAD"], text=True).strip() in info["OrbitRevision"]
        assert not (contents / "Frameworks").exists()
    with tempfile.TemporaryDirectory() as home:
        env = dict(os.environ, HOME=home)
        command = [contents / "MacOS/Orbit", "--check-config"]
        (Path(home) / other).parent.mkdir(parents=True, exist_ok=True)
        (Path(home) / other).write_text("invalid = [")
        assert "defaults" in subprocess.check_output(command, env=env, text=True)
        path = Path(home) / config
        assert not path.exists()
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(Path("tests/fixtures/example.toml").read_bytes())
        assert str(path) in subprocess.check_output(command, env=env, text=True)
    return (contents / "Resources/Orbit.icns").read_bytes()


root = ".config/orbit/"
stable = check("Orbit", "local.orbit.manager", root + "config.toml", root + "dev/config.toml")
dev = check("Orbit Dev", "local.orbit.dev", root + "dev/config.toml", root + "config.toml")
local = check("Orbit Local", "local.orbit.local", root + "local/config.toml", root + "config.toml")
assert len({stable, dev, local}) == 3
print("Stable, Dev and Local identity, icons and configuration isolation passed")

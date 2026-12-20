"""Package locally. Only the release target publishes to GitHub."""
import hashlib
import os
from pathlib import Path
import plistlib
import re
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

REPO = "HiteshGorana/Orbit"
URL = f"https://github.com/{REPO}/releases"
ACCOUNT = "local.orbit.manager"
PUBLIC_KEY = "R4qfIavySEnEMEqGv+ZR9Xmy5IUzt8KggxTGQx8qoio="
SDK = "2.11.0"
DIGEST = "34940e60a4f8a0b1c3bcbb8a6ecc15a0708b55d0b667e9a3bfc732df354bb89e"
BUILD = Path("build")


def run(*args):
    subprocess.run(args, check=True)


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def fetch_sdk(stage):
    archive = BUILD / f"Sparkle-{SDK}.tar.xz"
    if not archive.exists():
        tmp = stage / archive.name
        run("curl", "-fsSL", "--retry", "3", "-o", tmp,
            f"https://github.com/sparkle-project/Sparkle/releases/download/{SDK}/{archive.name}")
        tmp.replace(archive)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != DIGEST:
        raise SystemExit(f"Sparkle checksum mismatch. Remove {archive} before retrying.")
    sdk = stage / "sdk"
    sdk.mkdir()
    run("tar", "xf", archive, "-C", sdk)
    if output(sdk / "bin/generate_keys", "--account", ACCOUNT, "-p") != PUBLIC_KEY:
        raise SystemExit("Missing or incorrect Orbit update signing key")
    return sdk


def package(stage, version, identity):
    sdk = fetch_sdk(stage)
    app = stage / "Orbit.app"
    contents = app / "Contents"
    (contents / "MacOS").mkdir(parents=True)
    resources = contents / "Resources"
    resources.mkdir()
    for resource in Path("resources").iterdir():
        if resource.suffix in (".icns", ".ttf", ".txt"):
            shutil.copy(resource, resources)
    shutil.copy(sdk / "LICENSE", resources / "Sparkle-LICENSE.txt")
    shutil.copy("LICENSE", resources / "Orbit-LICENSE.txt")
    run("ditto", sdk / "Sparkle.framework", contents / "Frameworks/Sparkle.framework")
    info = plistlib.loads(Path("Info.plist").read_bytes())
    info.update(CFBundleVersion=version, CFBundleShortVersionString=version,
                LSMinimumSystemVersion="14.0", SUPublicEDKey=PUBLIC_KEY,
                SUFeedURL=f"{URL}/latest/download/appcast.xml",
                SUEnableAutomaticChecks=True, SUScheduledCheckInterval=86400,
                SUAllowsAutomaticUpdates=False, SUAllowsPackageUpdates=False,
                SURequireSignedFeed=True, SUVerifyUpdateBeforeExtraction=True)
    (contents / "Info.plist").write_bytes(plistlib.dumps(info))
    run("make", "release-executable", f"OUT={stage}", f"SPARKLE={sdk}")
    run("codesign", "--force", "--sign", identity, app)
    run("codesign", "--verify", "--deep", "--strict", app)
    dist = stage / "dist"
    dist.mkdir()
    archive = dist / "Orbit.zip"
    run("ditto", "-c", "-k", "--keepParent", app, archive)
    # Validate the actual download, including framework symlinks and both slices.
    unpacked = stage / "unpacked"
    run("ditto", "-x", "-k", archive, unpacked)
    installed = unpacked / "Orbit.app"
    run("codesign", "--verify", "--deep", "--strict", installed)
    binary = installed / "Contents/MacOS/Orbit"
    if not {"x86_64", "arm64"}.issubset(output("lipo", "-archs", binary).split()):
        raise SystemExit("Release must support both Intel and Apple silicon")
    output(binary, "--check-config", "tests/fixtures/example.toml")
    prefix = f"{URL}/download/v{version}/"
    run(sdk / "bin/generate_appcast", "--account", ACCOUNT,
        "--download-url-prefix", prefix, "--maximum-deltas", "0", dist)
    feed = dist / "appcast.xml"
    item = ET.parse(feed).find("./channel/item")
    enclosure = item.find("enclosure")
    ns = "{http://www.andymatuschak.org/xml-namespaces/sparkle}"
    if item.findtext(ns + "version") != version or enclosure.get("url") != prefix + archive.name:
        raise SystemExit("Appcast version or download URL mismatch")
    verify = (sdk / "bin/sign_update", "--account", ACCOUNT, "--verify")
    run(*verify, archive, enclosure.attrib[ns + "edSignature"])
    run(*verify, feed)
    for asset in (archive, feed):
        asset.replace(BUILD / asset.name)


def main():
    version = os.environ.get("VERSION", "")
    if not re.fullmatch(r"(?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){2}", version):
        raise SystemExit("Set VERSION to a release number such as 0.1.0")
    identity = os.environ["SIGN_IDENTITY"]
    if not identity or identity == "-":
        raise SystemExit("Use a persistent signing identity for releases")
    publish = sys.argv[1] == "release"
    notes = Path(f"docs/releases/{version}.md")
    if publish:
        if not notes.is_file():
            raise SystemExit(f"Add release notes in {notes}")
        head = output("git", "rev-parse", "HEAD")
        if output("git", "status", "--porcelain") or output(
                "gh", "api", f"repos/{REPO}/commits/main", "--jq", ".sha") != head:
            raise SystemExit("Release from a clean checkout matching GitHub main")
        tags = output("gh", "api", "--paginate", f"repos/{REPO}/releases",
                      "--jq", ".[] | select(.draft == false) | .tag_name")
        for tag in tags.splitlines():
            if not re.fullmatch(r"v\d+\.\d+\.\d+", tag):
                continue
            if tuple(map(int, tag[1:].split("."))) >= tuple(map(int, version.split("."))):
                raise SystemExit(f"Release must be newer than {tag}")
        run("make", "test")
    BUILD.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=BUILD) as stage:
        package(Path(stage), version, identity)
    if publish:
        run("gh", "release", "create", f"v{version}", "--repo", REPO, "--target", head,
            "--title", f"Orbit {version}", "--notes-file", notes,
            "--latest", BUILD / "Orbit.zip", BUILD / "appcast.xml")


if __name__ == "__main__":
    main()

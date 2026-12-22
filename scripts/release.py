"""Package locally. Only the release target publishes to GitHub."""
import base64
from dataclasses import dataclass
import hashlib
import json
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


@dataclass(frozen=True)
class Channel:
    name: str
    identifier: str
    key: str
    feed: str
    interval: int


STABLE = Channel("Orbit", "local.orbit.manager", "R4qfIavySEnEMEqGv+ZR9Xmy5IUzt8KggxTGQx8qoio=",
                 f"{URL}/latest/download/appcast.xml", 86400)

LOCAL = Channel("Orbit Local", "local.orbit.local", "", "", 0)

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
    return sdk


def sign_for_notarization(app, identity):
    framework = app / "Contents/Frameworks/Sparkle.framework"
    version = framework / "Versions/Current"
    services = version / "XPCServices"
    # Sign embedded executables inside out, keeping Sparkle's sandbox entitlements.
    flags = ("codesign", "--force", "--timestamp", "--options", "runtime", "--sign", identity)
    for nested in (services / "Downloader.xpc", services / "Installer.xpc",
                   version / "Autoupdate", version / "Updater.app", framework):
        run(*flags, "--preserve-metadata=entitlements", nested)
    run(*flags, app)


def notarize(app, profile):
    submission = app.parent / "submission.zip"
    run("ditto", "-c", "-k", "--keepParent", app, submission)
    run("xcrun", "notarytool", "submit", submission, "--keychain-profile", profile, "--wait")
    run("xcrun", "stapler", "staple", app)
    run("xcrun", "stapler", "validate", app)
    run("spctl", "--assess", "--type", "execute", app)


def build_app(stage, channel, version, identity, sdk=None):
    app = stage / f"{channel.name}.app"
    contents = app / "Contents"
    (contents / "MacOS").mkdir(parents=True)
    resources = contents / "Resources"
    resources.mkdir()
    for resource in Path("resources").iterdir():
        if resource.suffix in (".ttf", ".txt"):
            shutil.copy(resource, resources)
    icon = channel.name.replace(" ", "") + ".icns"
    shutil.copy(Path("resources") / icon, resources / "Orbit.icns")
    shutil.copy("LICENSE", resources / "Orbit-LICENSE.txt")
    info = plistlib.loads(Path("Info.plist").read_bytes())
    info.update(CFBundleName=channel.name, CFBundleIdentifier=channel.identifier,
                CFBundleVersion=version, CFBundleShortVersionString=version)
    if channel == LOCAL:
        info['OrbitLocalSigningIdentity'] = identity
        revision = output("git", "rev-parse", "--short=7", "HEAD")
        info["OrbitRevision"] = output("git", "rev-parse", "--abbrev-ref", "HEAD") + " · " + revision
    if sdk:
        shutil.copy(sdk / "LICENSE", resources / "Sparkle-LICENSE.txt")
        run("ditto", sdk / "Sparkle.framework", contents / "Frameworks/Sparkle.framework")
        info.update(LSMinimumSystemVersion="14.0", SUPublicEDKey=channel.key,
                    SUFeedURL=channel.feed, SUEnableAutomaticChecks=True,
                    SUScheduledCheckInterval=channel.interval, SUAllowsAutomaticUpdates=False,
                    SUAllowsPackageUpdates=False, SURequireSignedFeed=True,
                    SUVerifyUpdateBeforeExtraction=True)
    (contents / "Info.plist").write_bytes(plistlib.dumps(info))
    binary = contents / "MacOS/Orbit"
    if sdk:
        run("make", "release-executable", f"APP_BINARY={binary}", f"SPARKLE={sdk}")
    else:
        run("make", "dev-executable", f"APP_BINARY={binary}")
    if sdk and channel == STABLE and os.environ.get("ORBIT_NOTARY_PROFILE"):
        sign_for_notarization(app, identity)
    else:
        run("codesign", "--force", "--sign", identity, app)
    run("codesign", "--verify", "--deep", "--strict", app)
    return app


def package(stage, version, identity):
    profile = os.environ.get("ORBIT_NOTARY_PROFILE")
    if profile and not identity.startswith("Developer ID Application: "):
        raise SystemExit("Notarization requires a Developer ID Application signing identity")
    sdk = fetch_sdk(stage)
    signing = ("--account", STABLE.identifier)
    if output(sdk / "bin/generate_keys", *signing, "-p") != STABLE.key:
        raise SystemExit("Missing or incorrect Orbit update signing key")
    app = build_app(stage, STABLE, version, identity, sdk)
    if profile:
        notarize(app, profile)
    dist = stage / "dist"
    dist.mkdir()
    archive = dist / "Orbit.zip"
    run("ditto", "-c", "-k", "--keepParent", app, archive)
    # Validate the actual download, including framework symlinks and both slices.
    unpacked = stage / "unpacked"
    run("ditto", "-x", "-k", archive, unpacked)
    installed = unpacked / app.name
    run("codesign", "--verify", "--deep", "--strict", installed)
    if profile:
        run("xcrun", "stapler", "validate", installed)
    binary = installed / "Contents/MacOS/Orbit"
    if not {"x86_64", "arm64"}.issubset(output("lipo", "-archs", binary).split()):
        raise SystemExit("Release must support both Intel and Apple silicon")
    output(binary, "--check-config", "tests/fixtures/example.toml")
    prefix = f"{URL}/download/v{version}/"
    run(sdk / "bin/generate_appcast", *signing,
        "--download-url-prefix", prefix, "--maximum-deltas", "0", dist)
    feed = dist / "appcast.xml"
    tree = ET.parse(feed)
    item = tree.find("./channel/item")
    enclosure = item.find("enclosure")
    ns = "{http://www.andymatuschak.org/xml-namespaces/sparkle}"
    if tree.findtext("./channel/" + ns + "bundleIdentifier") != STABLE.identifier:
        raise SystemExit("Unexpected channel in signed appcast")
    if item.findtext(ns + "version") != version or enclosure.get("url") != prefix + archive.name:
        raise SystemExit("Appcast version or download URL mismatch")
    verify = (sdk / "bin/sign_update", *signing, "--verify")
    run(*verify, archive, enclosure.attrib[ns + "edSignature"])
    run(*verify, feed)
    BUILD.mkdir(exist_ok=True)
    for asset in (archive, feed):
        asset.replace(BUILD / asset.name)


def build_local():
    BUILD.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=BUILD) as stage:
        app = build_app(Path(stage), LOCAL, "1", os.environ["SIGN_IDENTITY"])
        target = BUILD / app.name
        if target.exists():
            target.rename(Path(stage) / "previous.app")
        app.rename(target)


def update_cask(version, archive):
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    tap = "HiteshGorana/homebrew-tap"
    path = "Casks/orbit.rb"
    current = json.loads(output("gh", "api", f"repos/{tap}/contents/{path}"))
    text = base64.b64decode(current["content"]).decode()
    text = re.sub(r'version "[^"]+"', f'version "{version}"', text, count=1)
    text = re.sub(r'sha256 "[0-9a-f]+"', f'sha256 "{digest}"', text, count=1)
    payload = json.dumps({
        "message": f"Update orbit to {version}",
        "content": base64.b64encode(text.encode()).decode(),
        "sha": current["sha"],
    })
    subprocess.run(["gh", "api", "--method", "PUT", f"repos/{tap}/contents/{path}", "--input", "-"],
                   input=payload, text=True, check=True)


def main():
    if sys.argv[1:] == ["local"]:
        return build_local()
    if sys.argv[1:] not in (["package"], ["release"]):
        raise SystemExit("Expected local, package or release")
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
        update_cask(version, BUILD / "Orbit.zip")


if __name__ == "__main__":
    main()

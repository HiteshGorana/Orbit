"""Package locally. Only the release target publishes to GitHub."""
from dataclasses import dataclass
import hashlib
import html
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
DEV = Channel("Orbit Dev", "local.orbit.dev", "/dDKBservftu4Ehgk184V+cNKZv4NMU64bUydOBkcjI=",
              f"{URL}/download/dev/appcast.xml", 3600)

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
    if channel in (DEV, LOCAL):
        revision = output("git", "rev-parse", "--short=7", "HEAD")
        info["OrbitRevision"] = (output("git", "rev-parse", "--abbrev-ref", "HEAD") if channel == LOCAL else "main" if sdk else "Dev") + " · " + revision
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
        flags = "-DORBIT_DEV" if channel == DEV else ""
        run("make", "release-executable", f"APP_BINARY={binary}", f"SPARKLE={sdk}", f"CHANNEL_FLAGS={flags}")
    else:
        flags = "-DORBIT_LOCAL" if channel == LOCAL else "-DORBIT_DEV"
        run("make", "dev-executable", f"APP_BINARY={binary}", f"CHANNEL_FLAGS={flags}")
    if sdk and channel == STABLE and os.environ.get("ORBIT_NOTARY_PROFILE"):
        sign_for_notarization(app, identity)
    else:
        run("codesign", "--force", "--sign", identity, app)
    run("codesign", "--verify", "--deep", "--strict", app)
    return app


def package(stage, version, identity, channel=STABLE):
    # Do not pass the CI secret to the compiler, app, or download tools.
    secret = None
    if channel == DEV and os.environ.get("GITHUB_ACTIONS"):
        secret = os.environ.pop("ORBIT_DEV_SPARKLE_KEY")
        if not secret:
            raise SystemExit("Missing Dev update signing key")
    profile = os.environ.get("ORBIT_NOTARY_PROFILE") if channel == STABLE else None
    if profile and not identity.startswith("Developer ID Application: "):
        raise SystemExit("Notarization requires a Developer ID Application signing identity")
    sdk = fetch_sdk(stage)
    signing = ("--account", channel.identifier)
    if not secret and output(sdk / "bin/generate_keys", *signing, "-p") != channel.key:
        raise SystemExit("Missing or incorrect Orbit update signing key")
    app = build_app(stage, channel, version, identity, sdk)
    if profile:
        notarize(app, profile)
    dist = stage / "dist"
    dist.mkdir()
    archive = dist / (f"OrbitDev-{version}.zip" if channel == DEV else "Orbit.zip")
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
    if channel == DEV:
        summary = html.escape(output("git", "log", "-1", "--format=%h · %s"))
        archive.with_suffix(".html").write_text(
            f"<p>{summary}</p><p>Experimental main build. Features may change.</p>")
    tag = "dev" if channel == DEV else f"v{version}"
    prefix = f"{URL}/download/{tag}/"
    if secret:
        # Only Sparkle needs access. The private staging directory is removed on exit.
        key = stage / "dev-key"
        key.touch(mode=0o600)
        key.write_text(secret)
        signing = ("--ed-key-file", key)
    run(sdk / "bin/generate_appcast", *signing,
        "--download-url-prefix", prefix, "--maximum-deltas", "0", dist)
    feed = dist / "appcast.xml"
    tree = ET.parse(feed)
    item = tree.find("./channel/item")
    enclosure = item.find("enclosure")
    ns = "{http://www.andymatuschak.org/xml-namespaces/sparkle}"
    if tree.findtext("./channel/" + ns + "bundleIdentifier") != channel.identifier:
        raise SystemExit("Unexpected channel in signed appcast")
    if item.findtext(ns + "version") != version or enclosure.get("url") != prefix + archive.name:
        raise SystemExit("Appcast version or download URL mismatch")
    verify = (sdk / "bin/sign_update", *signing, "--verify")
    run(*verify, archive, enclosure.attrib[ns + "edSignature"])
    run(*verify, feed)
    destination = BUILD / "dev" if channel == DEV else BUILD
    destination.mkdir(exist_ok=True)
    for asset in (archive, feed):
        asset.replace(destination / asset.name)


def development(mode):
    BUILD.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=BUILD) as stage:
        if mode in ("local", "dev-build"):
            app = build_app(Path(stage), LOCAL if mode == "local" else DEV, "1", os.environ["SIGN_IDENTITY"])
            target = BUILD / app.name
            if target.exists():
                target.rename(Path(stage) / "previous.app")
            app.rename(target)
        else:
            number = os.environ["GITHUB_RUN_NUMBER"]
            if not number.isdecimal():
                raise SystemExit("Invalid development build number")
            package(Path(stage), f"1.{number}.0", "-", DEV)


def main():
    if sys.argv[1] in ("local", "dev-build", "dev-package"):
        return development(sys.argv[1])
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

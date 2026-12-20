"""Check Orbit's Markdown conventions without running documented commands."""
import re
import shlex
from pathlib import Path
from urllib.parse import unquote, urlsplit


def headings(path):
    for title in re.findall(r"^#+ +(.+)$", path.read_text(), re.M):
        yield re.sub(r"[^\w -]", "", title.lower()).strip().replace(" ", "-")


def references(doc, line, targets):
    for href in re.findall(r"\]\(([^ )]+)\)", line):
        url = urlsplit(href)
        if url.scheme or url.netloc:
            continue
        path = doc.parent / unquote(url.path) if url.path else doc
        if not path.exists():
            yield f"missing link destination {href}"
        elif url.fragment and path.suffix == ".md" and unquote(url.fragment) not in headings(path):
            yield f"missing heading {href}"

    code = re.findall(r"`([^`]+)`", line)
    for name in code:
        if name.startswith(("build/", "/", "~/")):
            continue
        rooted = name.startswith(("src/", "tests/", "resources/", "vendor/"))
        if rooted or re.fullmatch(r"[\w./-]+(?:/|\.(?:c|h|py|awk|toml|icns))", name):
            if rooted:
                bases = [Path(".")]
            else:
                bases = [doc.parent, Path("src")]
            if not any((base / name).exists() for base in bases):
                yield f"missing path {name}"

    goals = []
    if doc == Path("tests/AGENTS.md"):
        if line.startswith("| "):
            goals += re.findall(r"`([\w-]+)`", line.split("|")[1])
        elif line.startswith("- "):
            goals += code
    for command in re.findall(r"(?:^\s*|`)make\s+([^`]+)", line):
        goals.extend(arg for arg in shlex.split(command) if re.fullmatch(r"[\w][\w.-]*", arg))
    for goal in goals:
        if goal not in targets:
            yield f"unknown Make target {goal}"


def main():
    rules = re.findall(r"^([\w-]+(?: +[\w-]+)*):(?!=)", Path("Makefile").read_text(), re.M)
    targets = set(" ".join(rules).split())
    docs = sorted(Path(".").glob("*.md"))
    for folder in ("src", "tests", "docs"):
        docs.extend(sorted(Path(folder).rglob("*.md")))
    errors = 0
    for doc in docs:
        for number, line in enumerate(doc.read_text().splitlines(), 1):
            for error in references(doc, line, targets):
                print(f"{doc}:{number}: {error}")
                errors += 1
    if errors:
        return 1
    print(f"Documentation references passed ({len(docs)} files)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

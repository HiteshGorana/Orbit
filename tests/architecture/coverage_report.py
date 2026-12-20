"""Aggregate all instrumented executables, including unused manager code."""
import json
import os
from pathlib import Path
import subprocess
import sys


METRICS = ("lines", "functions", "branches")


def compare(current, baseline):
    failures = []
    for key in METRICS:
        new, old = current[key], baseline[key]
        if not new["count"] or not old["count"]:
            raise ValueError(f"Missing {key} instrumentation")
        if new["covered"] * old["count"] < old["covered"] * new["count"]:
            failures.append(f'{key} fell from {old["covered"]}/{old["count"]} to {new["covered"]}/{new["count"]}')
    if failures:
        raise SystemExit("\n".join(failures))


def main():
    out = Path(sys.argv[1])
    binaries = out / "bin"
    args = [str(binaries / "Orbit.app/Contents/MacOS/Orbit"), "-instr-profile=" + str(out / "run.profdata"),
            "-ignore-filename-regex=/(vendor|tests)/"]
    for binary in sorted(binaries.glob("*-test")):
        args.extend(["-object", str(binary)])
    llvm = ["xcrun", "llvm-cov"]
    data = json.loads(subprocess.check_output(llvm + ["export", "-summary-only"] + args))["data"][0]
    files = {Path(entry["filename"]).resolve() for entry in data["files"]}
    missing = {p.resolve() for p in Path("src").rglob("*.c")} - files
    if missing or any(Path("src").resolve() not in p.parents for p in files):
        raise SystemExit(f"Unexpected coverage scope. Missing production units {missing}")
    totals = {k: {name: data["totals"][k][name] for name in ("covered", "count")} for k in METRICS}
    for key, result in totals.items():
        print(f'{key} {result["covered"]}/{result["count"]} ({data["totals"][key]["percent"]:.3f}%)')
    (out / "totals.json").write_text(json.dumps(totals, indent=2) + "\n")
    subprocess.run(llvm + ["show", "-format=html", "-show-branches=count", "-output-dir=" + str(out / "html")] + args, check=True)
    baseline = Path("tests/fixtures") / (out.name + ".json")
    compare(totals, json.loads(baseline.read_text()))
    if out.name == "coverage" and "COVERAGE_BASE" in os.environ:
        compare(totals, json.loads(Path(os.environ["COVERAGE_BASE"]).read_text()))


if __name__ == "__main__":
    main()

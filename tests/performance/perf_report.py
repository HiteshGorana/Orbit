#!/usr/bin/env python3
"""Repeatable performance and reliability regression reporter for Orbit.

Runs latency, scale, soak-test and (when Orbit is running) idle-test,
writes machine-readable JSON to build/perf-report.json and compares
against the historical PERFORMANCE.md reference (commit 63c2294).
"""
import json
import os
import platform
import re
import subprocess
import sys
import time

REF_COMMIT = "63c2294"
# Historical reference from PERFORMANCE.md (Apple M2, 3 disposable AppKit windows, 300 events)
REFERENCE = {
    "resize_finish_p99_ms": 37.399,
    "move_and_follow_finish_p99_ms": 27.904,
    "sustained_finish_p99_ms": 11.255,
    "burst_finish_p99_ms": 32.024,
    "idle_cpu_pct": 0.1324,
    "scale_500_layout_p99_us": 27.333,
    "scale_500_snapshot_p99_us": 2.875,
}


def run_cmd(cmd, timeout=300):
    t0 = time.monotonic()
    p = subprocess.run(cmd, shell=True, capture_output=True, text=True, timeout=timeout)
    return p.returncode, p.stdout, p.stderr, time.monotonic() - t0


def parse_latency(text):
    blocks = re.split(r"(?=CPU [0-9.]+ ms peak RSS)", text)[1:]
    names = ["resize", "move_and_follow", "sustained", "burst"]
    if len(blocks) != len(names):
        raise ValueError(f"Expected {len(names)} latency workloads, found {len(blocks)}")
    workloads = {}
    for name, b in zip(names, blocks):
        m_cpu = re.search(
            r"CPU ([0-9.]+) ms peak RSS (\d+) KiB malloc (\d+) calloc (\d+) realloc (\d+) free (\d+)", b
        )
        m_q = re.search(r"queue\s+p50 ([0-9.]+) p95 ([0-9.]+) p99 ([0-9.]+)", b)
        m_h = re.search(r"handler\s+p50 ([0-9.]+) p95 ([0-9.]+) p99 ([0-9.]+)", b)
        m_f = re.search(r"(?:end-to-end|completion)\s+p50 ([0-9.]+) p95 ([0-9.]+) p99 ([0-9.]+)", b)
        m_c = re.search(r"layouts (\d+) position (\d+) size (\d+) reads (\d+)", b)
        if not (m_cpu and m_q and m_h and m_f and m_c):
            raise ValueError(f"Incomplete latency results for {name}")
        workloads[name] = {
            "queue_ms": [float(x) for x in m_q.groups()],
            "handler_ms": [float(x) for x in m_h.groups()],
            "finish_ms": [float(x) for x in m_f.groups()],
            "counts": {
                "layouts": int(m_c.group(1)),
                "position_writes": int(m_c.group(2)),
                "size_writes": int(m_c.group(3)),
                "ax_reads": int(m_c.group(4)),
            },
            "cpu_ms": float(m_cpu.group(1)),
            "peak_rss_kib": int(m_cpu.group(2)),
            "direct_allocs": sum(int(x) for x in m_cpu.groups()[2:]),
        }
    probes = {}
    for m in re.finditer(
        r"main queue probes 25/25 worst ([0-9.]+) ms\n(\w+) batches \d+ peak queued \d+ final bounds ([0-9.]+) ms",
        text,
    ):
        probes[m.group(2)] = {
            "worst_probe_ms": float(m.group(1)),
            "final_bounds_ms": float(m.group(3)),
        }
    return {"workloads": workloads, "probes": probes}


def parse_scale(text):
    out = {}
    for line in text.splitlines():
        parts = line.split(",")
        if len(parts) < 13:
            continue
        if parts[0] == "500" and parts[1] == "1" and parts[3] == "balanced" and parts[4] == "layout":
            out["layout_500_balanced_us"] = [float(parts[9]), float(parts[10]), float(parts[11])]
        elif parts[0] == "500" and parts[1] == "32" and parts[4] == "snapshot":
            out["snapshot_500_32ws_us"] = [float(parts[9]), float(parts[10]), float(parts[11])]
    return out


def latency_checks(workloads):
    checks = []
    for name, w in workloads.items():
        if w["direct_allocs"] != 0:
            checks.append({"metric": f"{name}.direct_allocs", "status": "FAIL", "value": w["direct_allocs"]})
        ref_key = f"{name}_finish_p99_ms"
        ratio = w["finish_ms"][2] / REFERENCE[ref_key]
        status = "WARN" if ratio > 1.5 else "OK"
        checks.append({
            "metric": ref_key,
            "status": status,
            "value": w["finish_ms"][2],
            "reference": REFERENCE[ref_key],
            "ratio": round(ratio, 3),
        })
    return checks


def main():
    out_path = os.environ.get("ORBIT_PERF_OUT", "build/perf-report.json")
    os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)

    _, commit, _, _ = run_cmd("git rev-parse --short HEAD")
    _, cpu_brand, _, _ = run_cmd("sysctl -n machdep.cpu.brand_string")

    report = {
        "timestamp": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "commit": commit.strip(),
        "reference_commit": REF_COMMIT,
        "host": {
            "cpu": cpu_brand.strip(),
            "os": platform.mac_ver()[0],
            "arch": platform.machine(),
        },
    }

    print("Running make latency...", flush=True)
    rc, out, err, _ = run_cmd("make latency")
    if rc != 0:
        print(f"make latency failed: {err}", file=sys.stderr)
        return rc
    report["latency"] = parse_latency(out)

    print("Running make scale...", flush=True)
    rc, out, err, _ = run_cmd("make scale")
    if rc != 0:
        print(f"make scale failed: {err}", file=sys.stderr)
        return rc
    report["scale"] = parse_scale(out)

    print("Running make soak-test...", flush=True)
    rc, out, err, _ = run_cmd("make soak-test")
    if rc != 0:
        print(f"make soak-test failed: {err}", file=sys.stderr)
        return rc
    if os.path.exists("build/soak-report.json"):
        with open("build/soak-report.json") as f:
            report["soak"] = json.load(f)

    if not os.environ.get("ORBIT_SKIP_IDLE"):
        rc_p, _, _, _ = run_cmd("pgrep -f '/Orbit --recovery-worker$'")
        if rc_p == 0:
            print("Running make idle-test...", flush=True)
            rc, out, _, _ = run_cmd("make idle-test")
            m = re.search(
                r"([0-9.]+)s combined average ([0-9.]+)%, peak interval ([0-9.]+)%, intervals >= 0.2%: (\d+)/60",
                out,
            )
            if rc == 0 and m:
                report["idle"] = {
                    "elapsed_sec": float(m.group(1)),
                    "avg_cpu_pct": float(m.group(2)),
                    "peak_interval_pct": float(m.group(3)),
                    "intervals_above_0_2": int(m.group(4)),
                }

    report["checks"] = latency_checks(report["latency"]["workloads"])
    hard_fail = any(c["status"] == "FAIL" for c in report["checks"])
    with open(out_path, "w") as f:
        json.dump(report, f, indent=2)
    print(f"Wrote {out_path}")
    for c in report["checks"]:
        print(f"  [{c['status']}] {c['metric']}: {c['value']} (ref {c.get('reference', 0)})")
    return 1 if hard_fail else 0


if __name__ == "__main__":
    sys.exit(main())

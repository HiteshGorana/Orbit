"""Short simulated workload budgets. Use process CPU to exclude deliberate sleeps."""
import json
from pathlib import Path
import sys


def check(report):
    ops = report["active_ops"]
    if ops < 1000 or report["seed"] != 418:
        raise ValueError("Incomplete or unexpected workload")
    cpu = (report["post_idle"]["cpu_ms"] - report["warmup"]["cpu_ms"]) * 1000 / ops
    growth = report["growth"]["footprint_kib"]
    print(f"Resource check {cpu:.2f} µs CPU/op, {growth:+.1f} KiB footprint")
    if not 0 < cpu <= 35:
        raise ValueError("CPU budget exceeded or unavailable (35 µs/op)")
    if not growth <= 8192 or report["post_idle"]["footprint_kib"] <= 0:
        raise ValueError("Footprint growth exceeded 8 MiB or unavailable")


if __name__ == "__main__":
    check(json.loads(Path(sys.argv[1]).read_text()))

"""Exercise guard failures without changing checked-in thresholds."""
import unittest

from architecture.coverage_report import compare, METRICS
from performance.resource_check import check


class QualityTests(unittest.TestCase):
    def test_each_metric_blocks_even_a_sub_percent_drop(self):
        base = {key: {"covered": 10001, "count": 20000} for key in METRICS}
        compare(base, base)
        for key in METRICS:
            with self.subTest(metric=key), self.assertRaisesRegex(SystemExit, key):
                compare({**base, key: {"covered": 10001, "count": 20001}}, base)

    def test_missing_branch_data(self):
        empty = {key: {"covered": 1, "count": 1} for key in METRICS}
        empty["branches"] = {"covered": 0, "count": 0}
        with self.assertRaisesRegex(ValueError, "branches"):
            compare(empty, empty)

    def test_resource_limits(self):
        report = {"seed": 418, "active_ops": 1000, "warmup": {"cpu_ms": 100},
                  "post_idle": {"cpu_ms": 135, "footprint_kib": 10000},
                  "growth": {"footprint_kib": 8192}}
        check(report)
        with self.assertRaisesRegex(ValueError, "Footprint"):
            check({**report, "growth": {"footprint_kib": 8193}})
        with self.assertRaisesRegex(ValueError, "CPU"):
            check({**report, "post_idle": {"cpu_ms": 136, "footprint_kib": 10000}})


if __name__ == "__main__":
    unittest.main()

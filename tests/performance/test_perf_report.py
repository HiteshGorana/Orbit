import unittest

from perf_report import latency_checks, parse_latency


class LatencyReportTest(unittest.TestCase):
    block = """CPU 1 ms peak RSS 42 KiB malloc 0 calloc 0 realloc 0 free 0
queue p50 1 p95 2 p99 3
handler p50 2 p95 3 p99 4
end-to-end p50 3 p95 5 p99 8
layouts 300 position 900 size 300 reads 132
"""

    def test_follow_regression(self):
        slow = self.block.replace("p99 8", "p99 50")
        workloads = parse_latency(self.block + slow + self.block * 2)["workloads"]
        checks = latency_checks(workloads)
        self.assertEqual(len(checks), 4)
        self.assertEqual([c["metric"] for c in checks if c["status"] == "WARN"],
                         ["move_and_follow_finish_p99_ms"])

    def test_allocations_still_fail(self):
        workloads = parse_latency(self.block.replace("malloc 0", "malloc 1") + self.block * 3)["workloads"]
        failures = [c["metric"] for c in latency_checks(workloads) if c["status"] == "FAIL"]
        self.assertEqual(failures, ["resize.direct_allocs"])

    def test_incomplete_latency(self):
        for text in (self.block * 3, self.block * 3 + self.block.replace("handler", "unknown")):
            with self.assertRaises(ValueError):
                parse_latency(text)


if __name__ == "__main__":
    unittest.main()

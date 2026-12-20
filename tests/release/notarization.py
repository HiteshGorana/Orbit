"""Run from the repository root with python3 tests/release/notarization.py."""
import runpy
import unittest
from pathlib import Path
from unittest.mock import patch

release = runpy.run_path("scripts/release.py")


class Notarization(unittest.TestCase):
    def test_local_identity_rejected_before_build(self):
        with patch.dict("os.environ", ORBIT_NOTARY_PROFILE="test"):
            with self.assertRaisesRegex(SystemExit, "Developer ID Application"):
                release["package"](Path("."), "1.2.3", "Local")

    def test_ticket_required_before_assessment(self):
        app = Path("Orbit.app")
        calls = []
        with patch.dict(release["notarize"].__globals__, run=lambda *args: calls.append(args)):
            release["notarize"](app, "test")
        self.assertEqual([args[1:3] for args in calls[1:]], [
            ("notarytool", "submit"), ("stapler", "staple"), ("stapler", "validate"),
            ("--assess", "--type")])
        self.assertIn("--wait", calls[1])

    def test_submission_failure_stops_pipeline(self):
        calls = []

        def reject(*args):
            calls.append(args)
            if "submit" in args:
                raise RuntimeError

        with patch.dict(release["notarize"].__globals__, run=reject):
            with self.assertRaises(RuntimeError):
                release["notarize"](Path("Orbit.app"), "test")
        self.assertEqual(len(calls), 2)


if __name__ == "__main__":
    unittest.main()

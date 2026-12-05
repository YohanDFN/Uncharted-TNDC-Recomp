"""Runner regression tests using child processes with controlled output."""

from contextlib import redirect_stdout
from io import StringIO
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

if sys.platform == "win32":
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scratch"))
    from auto_test import ENGINE_TEST, run_scenario


@unittest.skipUnless(sys.platform == "win32", "requires Windows process jobs")
class ValidationRunnerTests(unittest.TestCase):
    def run_fixture(self, program, *, deadline=5, observe=None):
        with TemporaryDirectory() as folder, redirect_stdout(StringIO()) as summary:
            result = run_scenario(
                [sys.executable, "-u", "-c", program], os.environ.copy(),
                Path(folder) / "runtime.log", {"EngineTest": ENGINE_TEST}, deadline,
                stop_after_markers=observe,
            )
            return result, summary.getvalue()

    def test_pass_requires_complete_counts(self):
        result, summary = self.run_fixture(
            "print('[U2 EngineTest] PASSED: 2/2 functional assertions')"
        )
        self.assertEqual(result, 0, summary)
        result, summary = self.run_fixture(
            "print('[U2 EngineTest] PASSED: 1/2 functional assertions')"
        )
        self.assertEqual(result, 1, summary)

    def test_native_exit_code_is_preserved_even_with_an_assertion(self):
        result, summary = self.run_fixture(
            "import sys, time; "
            "print('STOP: GPU library assertion failed'); time.sleep(.3); sys.exit(23)"
        )
        self.assertEqual(result, 23, summary)

    def test_native_assertion_fails_even_on_clean_exit(self):
        result, summary = self.run_fixture(
            "print('[U2 EngineTest] PASSED: 2/2 functional assertions'); "
            "print('[U2 EngineTest] FAILED (test.cpp:1): wrong value')"
        )
        self.assertEqual(result, 1, summary)

    def test_deadline_without_marker_fails(self):
        result, summary = self.run_fixture("import time; time.sleep(10)", deadline=1, observe=0)
        self.assertEqual(result, 1, summary)
        self.assertIn("EngineTest", summary)

    def test_hybrid_stops_after_marker(self):
        result, summary = self.run_fixture(
            "import time; print('[U2 EngineTest] PASSED: 2/2 functional assertions'); time.sleep(10)",
            deadline=3, observe=0,
        )
        self.assertEqual(result, 0, summary)

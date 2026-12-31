# Author: kevin-mcm
# Date:   2026-12-31
"""Tests of compare.py, with programs that print times as cppi_bench does.

    python3 -m unittest discover bench
"""

import json
import pathlib
import subprocess
import sys
import tempfile
import unittest

COMPARE = pathlib.Path(__file__).with_name("compare.py")

# Prints the times of one round, a different one each time it runs, and notes its turn.
PROGRAM = """#!{python}
import json, pathlib
turns = pathlib.Path({turns!r})
turn = turns.read_text().split().count({name!r})
turns.write_text(turns.read_text() + {name!r} + "\\n")
rounds = json.loads({rounds!r})
times = rounds[min(turn, len(rounds) - 1)]
print(json.dumps({{"benchmarks": [
    {{"name": name, "cpu_time": time, "real_time": 1, "time_unit": {unit!r}}}
    if isinstance(time, (int, float)) else
    {{"name": name, "error_occurred": True, "error_message": time, "cpu_time": 0, "real_time": 0, "time_unit": {unit!r}}}
    for name, time in times.items()
]}}))
"""


class CompareTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = pathlib.Path(folder.name)
        self.turns = self.folder / "turns"
        self.turns.write_text("")

    def program(self, name, *rounds, unit="us"):
        """A program with these times in each round, or an error instead of a time; the last round repeats."""
        path = self.folder / name
        path.write_text(PROGRAM.format(python=sys.executable, turns=str(self.turns), name=name, rounds=json.dumps(rounds), unit=unit))
        path.chmod(0o755)
        return path

    def compare(self, before, after):
        return subprocess.run([sys.executable, COMPARE, before, after], capture_output=True, text=True)

    def test_the_same_times_pass(self):
        result = self.compare(self.program("before", {"BM_Run": 100}), self.program("after", {"BM_Run": 100}))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("| `BM_Run` | 100 µs | 100 µs | +0% |", result.stdout)

    def test_a_benchmark_that_takes_twice_as_long_fails(self):
        before = self.program("before", {"BM_Run": 100, "BM_Step": 20})
        result = self.compare(before, self.program("after", {"BM_Run": 200, "BM_Step": 20}))
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn("more than 50% slower: `BM_Run`.", result.stdout)
        self.assertIn("| `BM_Run` | 100 µs | 200 µs | **+100%** |", result.stdout)
        self.assertIn("| `BM_Step` | 20 µs | 20 µs | +0% |", result.stdout)

    def test_up_to_half_as_long_again_passes(self):
        result = self.compare(self.program("before", {"BM_Run": 100}), self.program("after", {"BM_Run": 149}))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("+49%", result.stdout)

    def test_a_faster_version_passes(self):
        result = self.compare(self.program("before", {"BM_Run": 100}), self.program("after", {"BM_Run": 40}))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("-60%", result.stdout)

    def test_slow_rounds_do_not_count(self):
        slow, normal = {"BM_Run": 300}, {"BM_Run": 100}
        result = self.compare(self.program("before", normal), self.program("after", slow, normal, slow))
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_the_versions_take_turns(self):
        self.compare(self.program("before", {"BM_Run": 100}), self.program("after", {"BM_Run": 100}))
        self.assertEqual(self.turns.read_text().split(), ["before", "after"] * 5)

    def test_the_units_may_change(self):
        before = self.program("before", {"BM_Run": 100}, unit="us")
        result = self.compare(before, self.program("after", {"BM_Run": 0.1}, unit="ms"))
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertIn("| `BM_Run` | 100 µs | 100 µs | +0% |", result.stdout)

    def test_a_benchmark_of_only_one_version_does_not_fail(self):
        before = self.program("before", {"BM_Run": 100, "BM_Old": 10})
        result = self.compare(before, self.program("after", {"BM_Run": 100, "BM_New": 5000}))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("| `BM_New` | – | 5 ms | – |", result.stdout)
        self.assertIn("| `BM_Old` | 10 µs | – | – |", result.stdout)

    def test_nothing_in_common_fails_without_a_table(self):
        result = self.compare(self.program("before", {"BM_Old": 100}), self.program("after", {"BM_New": 100}))
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("no benchmark in common", result.stderr)

    def test_a_benchmark_that_reports_an_error_fails_without_a_table(self):
        before = self.program("before", {"BM_Run": 100, "BM_Level": 50})
        result = self.compare(before, self.program("after", {"BM_Run": 100, "BM_Level": "the level does not compile"}))
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("BM_Level: the level does not compile", result.stderr)

    def test_a_program_that_breaks_fails_without_a_table(self):
        broken = self.folder / "after"
        broken.write_text("#!/bin/sh\necho 'cannot run' >&2\nexit 3\n")
        broken.chmod(0o755)
        result = self.compare(self.program("before", {"BM_Run": 100}), broken)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")
        self.assertIn("cannot run", result.stderr)


if __name__ == "__main__":
    unittest.main()

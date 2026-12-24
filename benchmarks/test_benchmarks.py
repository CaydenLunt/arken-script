"""Run separately from tests/run-tests.sh with python benchmarks/test_benchmarks.py."""
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

import run
from fixtures import generate, SIZES, WORKLOADS


class Analysis(unittest.TestCase):
    def test_statistics_and_units(self):
        row = run.summarize([3000, 1000, 2000], 10, 100)
        self.assertEqual(row["median_ns"], 2000)
        self.assertEqual(row["min_ns"], 1000)
        self.assertEqual(row["max_ns"], 3000)
        self.assertEqual(row["stdev_ns"], 1000)
        self.assertEqual(row["declarations_s"], 5_000_000)
        self.assertEqual(row["bytes_s"], 50_000_000)
        self.assertIsNone(run.summarize([1], 1, 1)["stdev_ns"])

    def test_bad_measurements(self):
        for samples in ([], [0], [-1], [float("nan")], [float("inf")]):
            with self.assertRaises(ValueError):
                run.summarize(samples, 1, 1)
        case = generate("lookup", 10)
        bad = dict(tokens=case.tokens, nodes=case.nodes, declarations=10,
                   cross_file=0, references=0, frequency=1, ticks=[1])
        with self.assertRaisesRegex(ValueError, "references"):
            run.validate(bad, case, 10, "resolver", 1)

    def test_comparison(self):
        row = dict(median_ns=100, fixture_sha256="a")
        self.assertEqual(run.ratio(row, dict(row, median_ns=50)), 2)
        self.assertIsNone(run.ratio(row, None))
        with self.assertRaises(ValueError):
            run.ratio(row, dict(row, fixture_sha256="b"))

    def test_fixtures(self):
        for workload in WORKLOADS:
            for n in (*SIZES, 100000):
                with self.subTest(workload=workload, n=n):
                    fixture = generate(workload, n)
                    self.assertEqual(fixture, generate(workload, n))
                    data = b"".join(fixture.sources)
                    self.assertEqual(len(re.findall(rb"\b(?:int32|void)\s+\w+", data)), n)
                    self.assertEqual(len(fixture.sources), 2 if workload == "modules" else 1)
                    self.assertTrue(data.isascii())

    def test_cli_errors(self):
        for args in (["--quick", "--full"], ["--repetitions", "0"], ["--warmups", "-1"],
                     ["--lexer", "--lexer"], ["--compare", "same", "--output", "same"]):
            result = subprocess.run([sys.executable, str(run.HERE/"run.py"), *args],
                                    capture_output=True)
            self.assertNotEqual(result.returncode, 0)


class Harness(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        cls.folder = Path(cls.temp.name)
        cls.binaries, _ = run.build(cls.folder)

    def test_all_stages(self):
        for workload in WORKLOADS:
            case = generate(workload, 10)
            paths = []
            for i, data in enumerate(case.sources):
                paths.append(self.folder / f"{i}.ark")
                paths[-1].write_bytes(data)
            for stage in run.STAGES:
                with self.subTest(workload=workload, stage=stage):
                    row = run.measure(self.binaries, paths, stage, case, 10, 1, 2)
                    self.assertEqual(len(row["elapsed_ns"]), 2)
                    self.assertEqual(row["allocation_calls"] == 0, stage == "lexer")
                    self.assertEqual(row["peak_bytes"] == 0, stage == "lexer")
                    if stage == "resolver":
                        # Graph, then binding storage and buckets per file.
                        # The two-file fixture also indexes modules and members.
                        self.assertEqual(row["allocation_calls"], 7 if workload == "modules" else 3)

    def test_reject_invalid_inputs(self):
        path = self.folder/"bad.ark"
        for stage, data in (("lexer", b"@"), ("parser", b"void f(){"),
                            ("resolver", b"void f(){missing;}"),
                            ("frontend", b"void f(){int32 x;int32 x;}")):
            path.write_bytes(data)
            result = subprocess.run([str(self.binaries[0]), stage, "1", "1", str(path)],
                                    capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(b"benchmark:", result.stderr)

    def test_cli_round_trip(self):
        baseline = self.folder/"before.json"
        output = self.folder/"after.json"
        command = [sys.executable, str(run.HERE/"run.py"), "--quick", "--parser", "--lexer",
                   "--workload", "nested", "--warmups", "1", "--repetitions", "2"]
        subprocess.run([*command, "--output", str(baseline)], check=True, stdout=subprocess.PIPE)
        subprocess.run([*command, "--compare", str(baseline), "--output", str(output)],
                       check=True, stdout=subprocess.PIPE)
        before = json.loads(baseline.read_text())
        after = json.loads(output.read_text())
        self.assertEqual(len(after["results"]), 4)
        self.assertIn("compiler", after["build"])
        self.assertIn("clock", after["environment"])
        for i, row in enumerate(after["results"]):
            self.assertEqual(row["vs_baseline"], row["median_ns"]/before["results"][i]["median_ns"])
            if i >= 2:
                self.assertEqual(row["scale"], row["median_ns"]/after["results"][i-2]["median_ns"])
            else:
                self.assertIsNone(row["scale"])


if __name__ == "__main__":
    unittest.main()

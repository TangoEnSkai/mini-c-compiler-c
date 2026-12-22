"""Compares the parser's output for the sample programs with recorded output."""

import pathlib
import re
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
SAMPLES = sorted((ROOT / "samples").glob("*.mc"))


def run(program, sample):
    """Runs a stage on a sample; returns its standard output and the AST file."""
    with tempfile.TemporaryDirectory() as tmp:
        tmp = pathlib.Path(tmp)
        # The input and output file names are fixed in the source code.
        (tmp / "armstrong.mc").write_bytes(sample.read_bytes())
        out = subprocess.run([ROOT / "build" / program], cwd=tmp, capture_output=True, timeout=10, check=True)
        ast = tmp / "armstrong.ast"
        return out.stdout.decode(), ast.read_text() if ast.exists() else ""


class Golden(unittest.TestCase):
    def check(self, sample, suffix, got):
        want = (ROOT / "tests" / "golden" / sample.name).with_suffix(suffix).read_text()
        self.assertEqual(got, want)

    def test_samples_exist(self):
        self.assertTrue(SAMPLES)

    def test_ast(self):
        for sample in SAMPLES:
            with self.subTest(sample.name):
                self.check(sample, ".ast", run("sdt", sample)[1])

    def test_reductions(self):
        for sample in SAMPLES:
            with self.subTest(sample.name):
                out, _ = run("lr", sample)
                self.assertIn("vaild source", out)
                rules = re.findall(r"reduced rule number  = (\d+)", out)
                self.check(sample, ".rules", "".join(r + "\n" for r in rules))


if __name__ == "__main__":
    unittest.main()

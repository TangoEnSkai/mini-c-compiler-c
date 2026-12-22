import pathlib
import tempfile
import unittest

from minic import ROOT, TestCase, minic

SAMPLE = ROOT / "samples" / "perfect.mc"


class CommandLine(TestCase):
    def test_help(self):
        status, out, err = minic("--help")
        self.assertEqual((status, err), (0, ""))
        self.assertTrue(out.startswith("usage: minic"))

    def test_invalid_usage(self):
        for args in ([], ["--emit=x", SAMPLE], ["-x", SAMPLE], [SAMPLE, SAMPLE], [SAMPLE, "-o"], ["--emit=ast"]):
            with self.subTest(args):
                status, out, err = minic(*args)
                self.assertEqual((status, out), (2, ""))
                self.assertTrue(err.startswith("usage: minic"))

    def test_missing_input(self):
        status, _, err = minic("missing.mc")
        self.assertEqual((status, err), (2, "minic: missing.mc: No such file or directory\n"))

    def test_input_is_a_directory(self):
        status, _, err = minic(ROOT)
        self.assertEqual((status, err), (2, f"minic: {ROOT}: Is a directory\n"))

    def test_output_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp) / "out"
            self.assertEqual(minic("--emit=ast", "-o", path, SAMPLE), (0, "", ""))
            self.assertEqual(path.read_text(), minic("--emit=ast", SAMPLE)[1])
            status, _, err = minic("--emit=ast", "-o", pathlib.Path(tmp) / "no" / "out", SAMPLE)
            self.assertEqual(status, 2)
            self.assertIn("No such file or directory", err)

    def test_errors_name_the_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp) / "bad.mc"
            path.write_text("int 1;")
            status, out, err = minic(path)
            self.assertEqual((status, out), (1, ""))
            self.assertTrue(err.startswith(f"{path}:1:5: error: "))


if __name__ == "__main__":
    unittest.main()

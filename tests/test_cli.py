import os
import pathlib
import subprocess
import tempfile
import unittest

from minic import MINIC, ROOT, TestCase, minic

SAMPLE = ROOT / "samples" / "perfect.mc"


class CommandLine(TestCase):
    def test_help(self):
        status, out, err = minic("--help")
        self.assertEqual((status, err), (0, ""))
        self.assertTrue(out.startswith("usage: minic"))

    def test_invalid_usage(self):
        for args in ([], ["--emit=x", SAMPLE], ["-x", SAMPLE], [SAMPLE, SAMPLE], [SAMPLE, "-o"], ["--emit=ast"],
                     ["--trace", "--emit=ucode", SAMPLE]):  # fmt: skip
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

    def test_errors_keep_the_output_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp) / "out"
            for source, stages in [
                ("void main() { @ }", ["tokens", "rules", "ast", "ucode", "run"]),
                ("void main() { 1 1 }", ["rules", "ast", "ucode", "run"]),
                ("void main() { x; }", ["ucode", "run"]),
            ]:
                for stage in stages:
                    with self.subTest(source, stage=stage):
                        path.write_text("keep")
                        args = [] if stage == "run" else [f"--emit={stage}"]
                        status, out, err = minic(*args, "-o", path, "-", stdin=source)
                        self.assertEqual((status, out, path.read_text()), (1, "", "keep"))
                        self.assertEqual(err.count("error:"), 1)

    def test_output_file_of_every_stage(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp) / "out"
            for args in (["--emit=tokens"], ["--emit=rules"], ["--emit=ucode"], []):
                with self.subTest(args):
                    self.assertEqual(minic(*args, "-o", path, SAMPLE), (0, "", ""))
                    self.assertEqual(path.read_text(), minic(*args, SAMPLE)[1])

    def test_runtime_errors_keep_what_was_written(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp) / "out"
            self.assertEqual(minic("-o", path, "-", stdin="void main() { write(1); write(1 / 0); }")[0], 3)
            self.assertEqual(path.read_text(), "1\n")

    def test_failing_output_ends_the_program(self):
        """The output is buffered, so it takes a while until writing fails."""
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp) / "t.mc"
            for body in ("while (1) write(1);", "write(1);"):
                path.write_text(f"void main() {{ {body} }}")
                with self.subTest(body), open(os.devnull, "rb") as read_only:
                    p = subprocess.run([MINIC, path], stdout=read_only, stderr=subprocess.PIPE, timeout=20)
                    self.assertEqual(p.returncode, 2)
                    self.assertRegex(p.stderr.decode(), r"^minic: standard output: .+\n$")

    def test_output_is_the_input(self):
        source = "void main() { write(1); }"
        with tempfile.TemporaryDirectory() as tmp:
            path, link, hard_link = (pathlib.Path(tmp) / name for name in ("a.mc", "link", "hard"))
            path.write_text(source)
            link.symlink_to(path)
            os.link(path, hard_link)
            for output in (path, link, hard_link):
                with self.subTest(output.name):
                    status, out, err = minic("-o", output, path)
                    self.assertEqual((status, out), (2, ""))
                    self.assertEqual(err, f"minic: {output}: is both the input and the output\n")
                    self.assertEqual(path.read_text(), source)
            with path.open("rb") as file:
                status = subprocess.run([MINIC, "-o", path, "-"], stdin=file, capture_output=True, timeout=60).returncode
            self.assertEqual((status, path.read_text()), (2, source))

    def test_errors_show_the_source(self):
        def shown(source):
            status, _, err = minic("--emit=tokens", "-", stdin=source)
            self.assertEqual(status, 1)
            return err.split("\n", 1)[1]

        cases = {
            "a\n  $ b\nc": "    2 |   $ b\n      |   ^\n",
            "\ta\t$": "    1 | \ta\t$\n      | \t \t^\n",
            "$\r\n": "    1 | $\n      | ^\n",
            "/* \u00e9\ud55c */ $": "    1 | /* \u00e9\ud55c */ $\n      |          ^\n",
            "/* \x1b\0 */ $": "    1 | /* ?? */ $\n      |          ^\n",
            "a" * 200 + "$" + "b" * 200: f"    1 | {'a' * 80}${'b' * 39}\n      | {' ' * 80}^\n",
            "/*" + "\ud55c" * 100 + "*/$" + "\ud55c" * 100: None,
        }
        for source, want in cases.items():
            with self.subTest(source):
                got = shown(source)
                self.assertNotIn("\ufffd", got)  # no part of a character
                if want:
                    self.assertTrue(got.startswith(want), got)

    def test_errors_name_the_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = pathlib.Path(tmp) / "bad.mc"
            path.write_text("int 1;")
            status, out, err = minic(path)
            self.assertEqual((status, out), (1, ""))
            self.assertTrue(err.startswith(f"{path}:1:5: error: "))


if __name__ == "__main__":
    unittest.main()

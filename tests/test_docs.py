"""Runs the programs and commands in the documentation."""

import re
import shutil
import subprocess
import unittest

from minic import MINIC, ROOT, SAMPLES, TestCase, messages, minic

DOCUMENTS = [ROOT / "README.md", *(path for name in ("docs", "notes", "samples") for path in sorted((ROOT / name).rglob("*.md")))]


def blocks(path, language):
    """Yields the line number and the text of the fenced blocks in a language."""
    for match in re.finditer(rf"^```{language}\n(.*?)^```$", path.read_text(), re.M | re.S):
        yield path.read_text()[: match.start()].count("\n") + 2, match[1]


class Documentation(TestCase):
    def test_programs(self):
        """Comments at the end of a program say what it prints and which warning or error it causes."""
        count = 0
        for path in DOCUMENTS[:1] + [ROOT / "docs" / "language.md"]:
            for line, program in blocks(path, "c"):
                with self.subTest(f"{path.name}:{line}"):
                    count += 1
                    prints = re.search(r"^// prints (.*)", program, re.M)
                    error = re.search(r"^// (runtime )?error: ([\d:]+): (.*)", program, re.M)
                    warnings = re.findall(r"^// warning: ([\d:]+): (.*)", program, re.M)
                    want = "".join(f"<stdin>:{position}: warning: {message}\n" for position, message in warnings)
                    self.assertTrue(prints or error, "the program says neither what it prints nor its error")
                    status, out, err = minic("-", stdin=program)
                    self.assertEqual(out.split(), prints[1].split() if prints else [])
                    if error:
                        kind = (error[1] or "") + "error"
                        self.assertEqual((status, messages(err)), (3 if error[1] else 1, want + f"<stdin>:{error[2]}: {kind}: {error[3]}\n"))
                    else:
                        self.assertEqual((status, messages(err)), (0, want))
        self.assertGreater(count, 10)

    @unittest.skipUnless(shutil.which("bash"), "needs bash")
    def test_commands(self):
        """Runs the lines that start with "$ " and compares what follows them."""
        count = 0
        for path in DOCUMENTS:
            for line, text in blocks(path, "console"):
                for command, want in re.findall(r"^\$ (.*)\n((?:(?!\$ ).*\n)*)", text, re.M):
                    with self.subTest(f"{path.name}:{line}", command=command):
                        count += 1
                        command = command.replace("./minic", f"'{MINIC}'")
                        done = subprocess.run(["bash", "-c", command + " 2>&1"], cwd=ROOT, capture_output=True, timeout=60)
                        self.assertEqual(done.stdout.decode(), want)
        self.assertGreater(count, 5)

    def test_every_instruction_is_documented(self):
        instructions = re.findall(r'X\([A-Z]+, "(\w+)", ([A-Z]+)\)', (ROOT / "src" / "ucode.h").read_text())
        self.assertGreater(len(instructions), 30)
        tables = "".join(re.findall(r"^\| `.*", (ROOT / "docs" / "ucode.md").read_text(), re.M))
        for name, operands in instructions:
            count = {"NONE": 0, "TWO": 2}.get(operands, 1)
            self.assertRegex(tables, rf"`{name}{' [a-z]' * count}`")

    def test_links(self):
        for path in DOCUMENTS:
            text = re.sub(r"^```.*?^```$", "", path.read_text(), flags=re.M | re.S)
            for target in re.findall(r"\]\(([^)]+)\)", text):
                if "://" in target:
                    continue
                with self.subTest(path.name, target=target):
                    file, _, anchor = target.partition("#")
                    linked = (path.parent / file) if file else path
                    self.assertTrue(linked.exists())
                    if anchor:
                        headings = re.findall(r"^#+ (.*)", linked.read_text(), re.M)
                        self.assertIn(anchor, [h.lower().replace(" ", "-") for h in headings])

    def test_index(self):
        """docs/README.md links to every document below docs."""
        index = ROOT / "docs" / "README.md"
        targets = re.findall(r"\]\(([^)#]+)", index.read_text())
        linked = {(index.parent / target).resolve() for target in targets}
        for path in sorted((ROOT / "docs").rglob("*.md")):
            with self.subTest(path.name):
                self.assertTrue(path == index or path in linked, f"{path} is missing in docs/README.md")

    def test_samples(self):
        """samples/README.md links to every sample and shows how to run it."""
        text = (ROOT / "samples" / "README.md").read_text()
        for sample in SAMPLES:
            with self.subTest(sample.name):
                self.assertIn(f"| [{sample.name}]({sample.name}) |", text)
                self.assertRegex(text, rf"(?m)^\$ .*\./minic samples/{sample.name}")


if __name__ == "__main__":
    unittest.main()

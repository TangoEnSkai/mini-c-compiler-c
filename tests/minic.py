"""Runs the compiler for the tests."""

import os
import pathlib
import re
import subprocess
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
MINIC = os.environ.get("MINIC", str(ROOT / "minic"))
SAMPLES = sorted((ROOT / "samples").glob("*.mc"))


def minic(*args, stdin=b""):
    """Runs the compiler; returns its exit status, standard output and standard error."""
    if isinstance(stdin, str):
        stdin = stdin.encode()
    p = subprocess.run([MINIC, *map(str, args)], input=stdin, capture_output=True, timeout=60)
    return p.returncode, p.stdout.decode(), p.stderr.decode(errors="replace")


def messages(err):
    """Removes the lines of the source that are shown below the messages."""
    return re.sub(r"^ *\d* \| .*\n", "", err, flags=re.M)


class TestCase(unittest.TestCase):
    maxDiff = None

    def assert_errors(self, source, *errors, args=()):
        """Checks that compiling fails with exactly the given "line:column: message" errors."""
        status, _, err = minic("-w", *args, "-", stdin=source)
        want = []
        for error in errors:
            position, message = error.split(": ", 1)
            want.append(f"<stdin>:{position}: error: {message}\n")
        self.assertEqual(messages(err), "".join(want), f"source: {source!r}")
        self.assertEqual(status, 1)

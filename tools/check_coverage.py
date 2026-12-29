#!/usr/bin/env python3
"""Fails if the tests cover too little of the source.

usage: llvm-cov export -summary-only ... | check_coverage.py PERCENT
"""

import json
import sys


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__.strip())
    minimum = float(sys.argv[1])
    totals = json.load(sys.stdin)["data"][0]["totals"]
    failed = False
    for kind in ("lines", "branches"):
        percent = totals[kind]["percent"]
        print(f"{kind}: {percent:.2f}% covered, at least {minimum:g}% needed")
        failed |= percent < minimum
    sys.exit(failed)


if __name__ == "__main__":
    main()

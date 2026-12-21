#!/usr/bin/env python3
"""Run the glance simulator and check what it logged, for the CTest scenarios.

    check_glance.py --expect REGEX [--expect REGEX ...] [--reject REGEX ...] -- COMMAND [ARGS ...]

Every --expect must match the output and no --reject may. The glance logs its
title and instruction each time they change ("Title: C3 Amiral Mouchez",
"Advice: Leave in 4 min | 16 min"), so a scenario can check what is on screen.
"""
import argparse
import re
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--expect", action="append", default=[])
    parser.add_argument("--reject", action="append", default=[])
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.command[1:] if args.command[:1] == ["--"] else args.command
    if not command:
        parser.error("no command after --")

    run = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                         errors="replace")
    sys.stdout.write(run.stdout)
    failures = []
    if run.returncode != 0:
        failures.append(f"exit status {run.returncode}")
    failures += [f"missing: {p}" for p in args.expect if not re.search(p, run.stdout)]
    failures += [f"unexpected: {p}" for p in args.reject if re.search(p, run.stdout)]
    for failure in failures:
        print(f"check_glance: {failure}", file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

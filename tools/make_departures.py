#!/usr/bin/env python3
"""Write a sample departures file (docs/departures-file.md) with times relative to now.

Used to seed the watch simulator and to put a known file on a watch, over USB or BLE.

    python3 tools/make_departures.py --scenario wait --out /tmp/fs/departures.json
"""

import argparse
import json
import os
import sys
import time

# Seconds from now to each departure, and data age in seconds.
SCENARIOS = {
    # 5 min walk + 1 min buffer: leave in 4 min for the bus in 10 min.
    "wait": {"age": 10, "departures": [(600, True), (1320, False)]},
    # Leave now for the bus in 6 min 30 s.
    "leave": {"age": 10, "departures": [(390, True), (1200, True)]},
    # Neither bus can be reached in time.
    "toolate": {"age": 10, "departures": [(120, True), (300, False)]},
    # Fetched 8 minutes ago: no instruction to leave.
    "stale": {"age": 480, "departures": [(420, True), (1020, False)]},
    # Leave in 4 min; if that bus is missed, a short-turn variant 15 min later.
    "variant": {"age": 10, "departures": [(600, True), (1500, False, "C3b")]},
    # The next bus is eight hours away: hours, not hundreds of minutes.
    "far": {"age": 10, "departures": [(8 * 3600, False), (9 * 3600, False)]},
    # No more service tonight.
    "none": {"age": 10, "departures": []},
}


def departure(now, offset, live, line=None):
    item = {"at": now + offset, "live": live}
    if line:
        item["line"] = line
    return item


def build(scenario, now, line, stop, direction, walk, buffer, line_color=None, line_text_color=None,
          mode=None):
    spec = SCENARIOS[scenario]
    board = {
        "schema": 1,
        "generatedAt": now - spec["age"],
        "line": line,
        "stop": stop,
        "direction": direction,
        "walkSec": walk,
        "bufferSec": buffer,
        "departures": [departure(now, *d) for d in spec["departures"]],
    }
    if mode:
        board["mode"] = mode
    if line_color:
        board["lineColor"] = line_color
    if line_text_color:
        board["lineTextColor"] = line_text_color
    return board


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--scenario", choices=sorted(SCENARIOS), default="wait")
    parser.add_argument("--out", help="output file (default: stdout)")
    parser.add_argument("--now", type=int, help="Unix time to use instead of the clock")
    parser.add_argument("--line", default="C3")
    parser.add_argument("--stop", default="Palais de Justice")
    parser.add_argument("--direction", default="Amiral Mouchez")
    parser.add_argument("--mode", choices=["bus", "tram", "metro", "train", "ferry"],
                        help="vehicle shown by the icon (default: bus)")
    parser.add_argument("--line-color", help='badge colour as GTFS route_color, e.g. "3FA435"')
    parser.add_argument("--line-text-color", help="badge text colour (default: black or white, by contrast)")
    parser.add_argument("--walk", type=int, default=300, help="walking time in seconds")
    parser.add_argument("--buffer", type=int, default=60, help="personal margin in seconds")
    args = parser.parse_args(argv)
    for option in ("line_color", "line_text_color"):
        value = (getattr(args, option) or "").lstrip("#").upper()
        if value and not (len(value) == 6 and all(c in "0123456789ABCDEF" for c in value)):
            parser.error(f"--{option.replace('_', '-')} must be six hex digits like 3FA435")
        setattr(args, option, value or None)

    now = args.now if args.now is not None else int(time.time())
    board = build(args.scenario, now, args.line, args.stop, args.direction, args.walk, args.buffer,
                  args.line_color, args.line_text_color, args.mode)
    text = json.dumps(board, ensure_ascii=False, separators=(",", ":")) + "\n"

    if args.out:
        os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
        with open(args.out, "w", encoding="utf-8") as f:
            f.write(text)
    else:
        sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())

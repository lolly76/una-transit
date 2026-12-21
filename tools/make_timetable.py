#!/usr/bin/env python3
"""Write a compact timetable for one stop and direction from an operator's GTFS feed.

The watch reads the result (docs/timetable-file.md) and works out the next departures on
its own, with no phone. Runs on any computer with Python 3.9 or later; no other package.

    # Find the operator's spelling of a stop
    python3 tools/make_timetable.py GTFS.zip --find-stop justice

    # C3 from P. de Justice towards Amiral Mouchez, for the next 60 days
    python3 tools/make_timetable.py GTFS.zip --line C3 --from "P. de Justice" \\
        --to "Amiral Mouchez" --out timetable.json

GTFS is the format most networks publish their timetables in (in France, on
transport.data.gouv.fr). The feed may be a .zip file or a folder of .txt files.
"""

import argparse
import csv
import datetime as dt
import io
import json
import os
import sys
import unicodedata
import zipfile

try:
    from zoneinfo import ZoneInfo
except ImportError:  # Python 3.8
    ZoneInfo = None

SCHEMA = 1
MAX_FILE_BYTES = 16 * 1024   # what the watch reads; keep in step with kMaxTimetableSize
MAX_PATTERNS = 52            # day letters a-z, A-Z
MAX_LINES = 8
MAX_PER_DAY = 400            # departures in one service day, the format's limit
MAX_SERVICE_SECONDS = 48 * 3600  # latest time in a service day the watch reads
DAY_LETTERS = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
NO_SERVICE = "."

# GTFS route_type to the watch's icon.
MODES = {0: "tram", 1: "metro", 2: "train", 3: "bus", 4: "ferry", 5: "tram", 11: "bus", 12: "train"}
# The extended route types many European feeds use, by hundreds.
EXTENDED_MODES = {1: "train", 2: "bus", 4: "metro", 5: "metro", 6: "metro", 7: "bus", 8: "bus",
                  9: "tram", 10: "ferry", 12: "ferry", 14: "tram"}
REQUIRED_TABLES = ("stops.txt", "routes.txt", "trips.txt", "stop_times.txt")
WATCH_LINE_BYTES = 7    # what the watch keeps of a line code
WATCH_NAME_BYTES = 31   # and of a stop or direction


def mode_of(route_type):
    """The watch's icon for a GTFS route_type, basic or extended; a bus when unknown."""
    try:
        code = int(route_type)
    except (TypeError, ValueError):
        return "bus"
    return MODES.get(code) or (EXTENDED_MODES.get(code // 100, "bus") if code >= 100 else "bus")


def clean_color(text):
    """Six hex digits in upper case, or None when the text is not a colour."""
    text = (text or "").strip().lstrip("#").upper()
    return text if len(text) == 6 and all(c in "0123456789ABCDEF" for c in text) else None


class Row(dict):
    """One line of a GTFS table, which names itself when a value cannot be read."""

    table = ""
    number = 0

    def __missing__(self, key):
        raise SystemExit(f"{self.table}: the column {key} is missing.")

    def bad(self, name, what):
        ident = f" (trip {self['trip_id']})" if self.get("trip_id") else ""
        raise SystemExit(f"{self.table} line {self.number}{ident}: {name} {self[name]!r} is not {what}.")

    def int(self, name):
        try:
            return int(self[name])
        except ValueError:
            self.bad(name, "a whole number")

    def time(self, name):
        """GTFS HH:MM:SS, possibly past 24:00, to seconds."""
        parts = self[name].split(":")
        if len(parts) != 3 or not all(p.isascii() and p.isdigit() for p in parts) \
                or int(parts[1]) > 59 or int(parts[2]) > 59:
            self.bad(name, "a time like 08:05:00")
        return int(parts[0]) * 3600 + int(parts[1]) * 60 + int(parts[2])

    def date(self, name):
        try:
            return dt.datetime.strptime(self[name], "%Y%m%d").date()
        except ValueError:
            self.bad(name, "a date like 20261221")


class Feed:
    """Reads GTFS tables from a .zip file or a folder."""

    def __init__(self, path):
        self.path = path
        self.zip = None
        self.prefix = ""
        if os.path.isfile(path):
            try:
                self.zip = zipfile.ZipFile(path)
            except zipfile.BadZipFile:
                raise SystemExit(f"{path} is not a zip file. A GTFS feed is a .zip file or a folder.")
            names = self.zip.namelist()
            # Some operators put the tables in one folder inside the zip.
            folders = {n.rsplit("/", 1)[0] + "/" for n in names if n.endswith("/stops.txt")}
            if "stops.txt" not in names and len(folders) == 1:
                self.prefix = folders.pop()
        elif not os.path.isdir(path):
            raise SystemExit(f"No GTFS feed at {path}: no such file or folder.")
        missing = [name for name in REQUIRED_TABLES if not self.has(name)]
        if missing:
            found = self.zip.namelist() if self.zip else os.listdir(path)
            raise SystemExit(f"{path} is not a GTFS feed: {', '.join(missing)} missing. "
                             f"It holds: {', '.join(sorted(found)[:12]) or 'nothing'}.")

    def has(self, name):
        if self.zip:
            return self.prefix + name in self.zip.namelist()
        return os.path.isfile(os.path.join(self.path, name))

    def rows(self, name):
        if not self.has(name):
            return
        if self.zip:
            stream = io.TextIOWrapper(self.zip.open(self.prefix + name), encoding="utf-8-sig", newline="")
        else:
            stream = open(os.path.join(self.path, name), encoding="utf-8-sig", newline="")
        with stream:
            reader = enumerate(csv.DictReader(stream), start=2)
            while True:
                try:
                    number, raw = next(reader)
                except StopIteration:
                    return
                except UnicodeDecodeError:
                    raise SystemExit(f"{name} is not in UTF-8, the encoding GTFS asks for.")
                except csv.Error as exc:
                    raise SystemExit(f"{name} cannot be read as CSV: {exc}.")
                row = Row({k.strip(): (v or "").strip() for k, v in raw.items() if k and isinstance(v, (str, type(None)))})
                row.table, row.number = name, number
                yield row


def fold(text):
    """Lower case without accents or punctuation, for matching stop names."""
    text = unicodedata.normalize("NFKD", text)
    text = "".join(c for c in text if not unicodedata.combining(c)).lower()
    return " ".join("".join(c if c.isalnum() else " " for c in text).split())


def clock(seconds):
    """Seconds after the start of the service day to HH:MM, possibly past 24:00."""
    return f"{seconds // 3600:02d}:{seconds // 60 % 60:02d}"


def call_time(stop_time):
    """Seconds of a stop time's departure (else arrival), or None when the feed gives neither."""
    for name in ("departure_time", "arrival_time"):
        if stop_time.get(name):
            return stop_time.time(name)
    return None


def ymd(date):
    return date.year * 10000 + date.month * 100 + date.day


def match_stops(stops, query):
    """Stop ids for a query: an id or code, else an exact name, else part of a name.

    Part of a name must point at stops sharing one name; several different names are
    refused instead of merged into one timetable.
    """
    q = fold(query)
    named = {s["stop_id"] for s in stops.values() if query in (s["stop_id"], s.get("stop_code", ""))}
    if not named:
        named = {sid for sid, s in stops.items() if q and fold(s["stop_name"]) == q}
    if not named:
        named = {sid for sid, s in stops.items() if q and q in fold(s["stop_name"])}
        names = sorted({stops[sid]["stop_name"] for sid in named})
        if len(names) > 1:
            raise SystemExit(f"{query!r} matches several stops: {', '.join(names)}. "
                             "Give the full name of one, or its id (see --find-stop).")
    # A station (location_type 1) stands for its platforms.
    for sid in list(named):
        named |= {c for c, s in stops.items() if s.get("parent_station") == sid}
    return named


def service_dates(feed, first, last):
    """service_id -> set of dates it runs between first and last, inclusive."""
    dates = {}
    weekdays = ["monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"]
    for row in feed.rows("calendar.txt"):
        start = max(row.date("start_date"), first)
        end = min(row.date("end_date"), last)
        days = dates.setdefault(row["service_id"], set())
        day = start
        while day <= end:
            if row.get(weekdays[day.weekday()]) == "1":
                days.add(day)
            day += dt.timedelta(days=1)
    for row in feed.rows("calendar_dates.txt"):
        day = row.date("date")
        if not first <= day <= last:
            continue
        days = dates.setdefault(row["service_id"], set())
        if row["exception_type"] == "1":
            days.add(day)
        elif row["exception_type"] == "2":
            days.discard(day)
    return dates


def feed_range(feed, services=None):
    """First and last date any service (or one of the given services) runs, or None."""
    lo = hi = None
    for row in feed.rows("calendar.txt"):
        if services is not None and row["service_id"] not in services:
            continue
        a, b = row.date("start_date"), row.date("end_date")
        lo, hi = min(lo or a, a), max(hi or b, b)
    for row in feed.rows("calendar_dates.txt"):
        if services is not None and row["service_id"] not in services:
            continue
        if row["exception_type"] == "1":
            d = row.date("date")
            lo, hi = min(lo or d, d), max(hi or d, d)
    return (lo, hi) if lo else None


def utc_offsets(tz_name, first, last):
    """[[unix, offsetSec], ...]: the offset from each instant on, covering first..last."""
    if ZoneInfo is None:
        raise SystemExit("Python 3.9 or later is needed for time zones.")
    try:
        tz = ZoneInfo(tz_name)
    except Exception as exc:  # unknown zone, or no tz database (pip install tzdata)
        raise SystemExit(f"Unknown time zone {tz_name!r}: {exc}")
    start = dt.datetime.combine(first - dt.timedelta(days=1), dt.time(), tz)
    end = dt.datetime.combine(last + dt.timedelta(days=2), dt.time(), tz)
    t = int(start.timestamp())
    offsets = [[t, int(start.utcoffset().total_seconds())]]
    # Hourly steps find every change; zones change on the hour or half hour.
    while t < end.timestamp():
        t += 1800
        off = int(dt.datetime.fromtimestamp(t, tz).utcoffset().total_seconds())
        if off != offsets[-1][1]:
            offsets.append([t, off])
    return offsets


class Table(dict):
    """A timetable as written to the file. eve: it starts with the night before the first day."""

    eve = False


def route_name(route):
    return route.get("route_short_name") or route.get("route_long_name") or route["route_id"]


def cut(text, size):
    """What the watch keeps of a text: its first bytes."""
    return text.encode("utf-8")[:size]


def build(feed, lines, from_query, to_query, start, days, direction=None, line_color=None,
          mode=None, timezone=None):
    if line_color and not clean_color(line_color):
        raise SystemExit(f"--line-color must be six hex digits like 3FA435, not {line_color!r}.")
    stops = {s["stop_id"]: s for s in feed.rows("stops.txt")}
    origin = match_stops(stops, from_query)
    dest = match_stops(stops, to_query)
    if not origin:
        raise SystemExit(f"No stop matches {from_query!r}. Try --find-stop.")
    if not dest:
        raise SystemExit(f"No stop matches {to_query!r}. Try --find-stop.")

    routes = {r["route_id"]: r for r in feed.rows("routes.txt")}
    wanted = [l.strip() for l in lines]
    if len(wanted) > MAX_LINES:
        raise SystemExit(f"At most {MAX_LINES} lines.")
    for i, name in enumerate(wanted):
        if any(cut(name, WATCH_LINE_BYTES) == cut(other, WATCH_LINE_BYTES) for other in wanted[:i]):
            raise SystemExit(f"The watch keeps {WATCH_LINE_BYTES} bytes of a line code, so it cannot tell "
                             f"{name!r} from another --line.")
    # A line is asked for by its short name, else its long name, else its route id.
    route_line = {}
    for i, name in enumerate(wanted):
        for key in ("route_short_name", "route_long_name", "route_id"):
            found = [rid for rid, r in routes.items() if r.get(key) == name and rid not in route_line]
            if found:
                route_line.update((rid, i) for rid in found)
                break
    unknown = [name for i, name in enumerate(wanted) if i not in route_line.values()]
    if unknown:
        known = sorted({route_name(r) for r in routes.values()})
        raise SystemExit(f"No route named {', '.join(unknown)}. Lines in this feed: {', '.join(known)}")

    trips = {}
    for t in feed.rows("trips.txt"):
        if t["route_id"] in route_line:
            trips[t["trip_id"]] = t

    # Trips repeated through a time window (frequencies.txt): their stop times are a
    # template, shifted to each start.
    frequencies = {}
    for f in feed.rows("frequencies.txt"):
        if f["trip_id"] in trips:
            frequencies.setdefault(f["trip_id"], []).append(f)
    first_time = {}  # trip_id -> (stop_sequence, seconds) of a repeated trip's first stop

    # Departure from the origin, for trips that reach the destination afterwards.
    calls = {}
    for st in feed.rows("stop_times.txt"):
        trip_id = st["trip_id"]
        if trip_id in frequencies:
            seq, time = st.int("stop_sequence"), call_time(st)
            if time is not None and (trip_id not in first_time or seq < first_time[trip_id][0]):
                first_time[trip_id] = (seq, time)
        if trip_id in trips and (st["stop_id"] in origin or st["stop_id"] in dest):
            calls.setdefault(trip_id, []).append(st)
    departures = []  # (service_id, seconds, line index)
    estimated = []   # frequency windows without fixed times, left out
    left_out = {"request": 0, "untimed": 0, "late": 0}
    used_origin, used_dest = {}, {}  # stop name -> trips, to name the stops actually served

    def add(service, seconds, line):
        if seconds > MAX_SERVICE_SECONDS:
            left_out["late"] += 1
        else:
            departures.append((service, seconds, line))

    for trip_id, items in calls.items():
        items.sort(key=lambda s: s.int("stop_sequence"))
        trip = trips[trip_id]
        line = route_line[trip["route_id"]]
        # Every call at the origin that a later call at the destination follows: a trip
        # that loops passes the boarding stop more than once.
        for i, st in enumerate(items):
            pickup = st.get("pickup_type") or "0"
            if st["stop_id"] not in origin or pickup == "1":
                continue
            later = [d for d in items[i + 1:]
                     if d["stop_id"] in dest and (d.get("drop_off_type") or "0") != "1"]
            if not later:
                continue
            # Two boarding stops in a row (a terminus's set-down and pick-up stops, two
            # platforms sharing a name) are one departure: the last call before the ride.
            following = next((n for n in items[i + 1:] if n is later[0] or
                              (n["stop_id"] in origin and (n.get("pickup_type") or "0") != "1")), None)
            if following is not later[0]:
                continue
            regular = [d for d in later if (d.get("drop_off_type") or "0") == "0"]
            if pickup != "0" or not regular:
                # Types 2 and 3: call the operator first, or arrange it with the driver.
                left_out["request"] += 1
                continue
            board = call_time(st)
            if board is None:
                left_out["untimed"] += 1
                continue
            if trip_id not in frequencies:
                add(trip["service_id"], board, line)
            else:
                offset = board - first_time.get(trip_id, (0, board))[1]
                for f in frequencies[trip_id]:
                    begin, end = f.time("start_time"), f.time("end_time")
                    headway = f.int("headway_secs")
                    if f.get("exact_times") != "1":
                        # Only a headway: the times are not known in advance.
                        estimated.append((wanted[line], begin, end, headway))
                        continue
                    if headway <= 0:
                        raise SystemExit(f"Trip {trip_id}: headway_secs must be positive.")
                    run = begin
                    while run < end:  # the window's end is exclusive
                        add(trip["service_id"], run + offset, line)
                        run += headway
            for used, sid in ((used_origin, st["stop_id"]), (used_dest, regular[0]["stop_id"])):
                name = stops[sid]["stop_name"]
                used[name] = used.get(name, 0) + 1
    if left_out["request"]:
        print(f"Warning: {left_out['request']} trips can only be boarded or left on request "
              "(GTFS pickup_type or drop_off_type 2 or 3: call the operator or ask the driver). "
              "They are left out of the timetable.", file=sys.stderr)
    if left_out["untimed"]:
        print(f"Warning: {left_out['untimed']} trips have no time at the boarding stop (the feed "
              "only times some stops). They are left out of the timetable.", file=sys.stderr)
    if left_out["late"]:
        print(f"Warning: {left_out['late']} departures leave more than 48 hours after the start of "
              "their service day, which the watch does not read. They are left out of the "
              "timetable.", file=sys.stderr)
    for line, begin, end, headway in sorted(set(estimated)):
        print(f"Warning: line {line} runs about every {headway // 60} min from {clock(begin)} to "
              f"{clock(end)} with no fixed times (GTFS frequencies, exact_times 0). Those "
              f"departures are left out of the timetable.", file=sys.stderr)
    if not departures:
        if estimated:
            raise SystemExit("These lines only give a frequency between the two stops, no fixed "
                             "times, so the watch cannot show departures.")
        if left_out["untimed"]:
            raise SystemExit("The feed gives no time at this boarding stop (it only times some "
                             "stops), so no timetable can be made. Choose a timed stop nearby.")
        if left_out["request"]:
            raise SystemExit("These lines only serve the two stops on request, so the watch "
                             "cannot show departures.")
        if left_out["late"]:
            raise SystemExit("Every departure leaves more than 48 hours after the start of its "
                             "service day, which the watch does not read.")
        raise SystemExit("No trip of these lines goes from the first stop to the second. "
                         "Check the direction, or the stops with --find-stop.")

    if feed_range(feed) is None:
        raise SystemExit("The feed has no calendar.")
    # What the feed says about these lines: outside it, a day is unknown, not without service.
    span = feed_range(feed, {service for service, _, _ in departures})
    if span is None:
        raise SystemExit("The feed's calendar has no day for these lines.")
    info = next(feed.rows("feed_info.txt"), {})
    covered_from, covered_to = span
    if info.get("feed_start_date"):
        covered_from = max(covered_from, info.date("feed_start_date"))
    if info.get("feed_end_date"):
        covered_to = min(covered_to, info.date("feed_end_date"))
    asked = start + dt.timedelta(days=days - 1)
    last = min(asked, covered_to)
    if last < start:
        raise SystemExit(f"The feed ends on {covered_to} for these lines, before {start}.")
    if last < asked:
        print(f"Warning: the feed ends on {covered_to} for these lines: the timetable covers "
              f"{(last - start).days + 1} days, not {days}.", file=sys.stderr)
    if start < covered_from:
        print(f"Warning: the feed starts on {covered_from} for these lines: the days before are "
              "written as days without service.", file=sys.stderr)
    eve = start - dt.timedelta(days=1)
    running = service_dates(feed, eve, last)

    by_day = {}
    for service, seconds, line in departures:
        for day in running.get(service, ()):
            if day >= covered_from:  # feed_info may start the feed after its calendar
                by_day.setdefault(day, set()).add((seconds, line))

    # The night before the first day belongs to the previous service day: keep its
    # departures after midnight, as a day of its own in front.
    night = tuple(sorted(d for d in by_day.get(eve, ()) if d[0] >= 86400))
    first = eve if night else start
    day_times = []
    day = first
    while day <= last:
        times = night if day == eve else tuple(sorted(by_day.get(day, ())))
        if len(times) > MAX_PER_DAY:
            raise SystemExit(f"{day}: {len(times)} departures; a timetable holds up to "
                             f"{MAX_PER_DAY} a day. Use fewer --line.")
        day_times.append(times)
        day += dt.timedelta(days=1)

    patterns, letters = [], []
    for times in day_times:
        if not times:
            letters.append(NO_SERVICE)
        else:
            if times not in patterns:
                patterns.append(times)
            index = patterns.index(times)
            if index >= MAX_PATTERNS:
                raise SystemExit(f"More than {MAX_PATTERNS} different days; use fewer --days.")
            letters.append(DAY_LETTERS[index])

    agency = next(feed.rows("agency.txt"), {})
    tz = timezone or agency.get("agency_timezone")
    if not tz:
        raise SystemExit("The feed gives no time zone (agency.txt, agency_timezone). "
                         "Give it with --timezone, for example --timezone Europe/Paris.")
    main = next(r for rid, r in routes.items() if route_line.get(rid) == 0)

    out = Table({
        "schema": SCHEMA,
        "generatedAt": int(dt.datetime.now(dt.timezone.utc).timestamp()),
        "line": wanted[0],
        "mode": mode or mode_of(main.get("route_type")),
    })
    out.eve = bool(night)

    def feed_color(route, column):
        value = route.get(column)
        if value and not clean_color(value):
            print(f"Warning: routes.txt gives {column} {value!r} for line {route_name(route)}, which "
                  "is not six hex digits. It is left out.", file=sys.stderr)
        return clean_color(value)

    color = clean_color(line_color) or feed_color(main, "route_color")
    if color:
        out["lineColor"] = color
        text_color = None if line_color else feed_color(main, "route_text_color")
        if text_color:
            out["lineTextColor"] = text_color
    out["stop"] = max(used_origin, key=used_origin.get)
    out["direction"] = direction or max(used_dest, key=used_dest.get)
    if len(wanted) > 1:
        out["lines"] = wanted
        colors = []
        for i in range(len(wanted)):
            route = next((r for rid, r in routes.items() if route_line.get(rid) == i), {})
            colors.append(feed_color(route, "route_color") or "")
        colors[0] = color or ""
        if any(colors[1:]):
            out["lineColors"] = colors
    for name in wanted:
        if len(name.encode("utf-8")) > WATCH_LINE_BYTES:
            print(f"Warning: the watch shows {WATCH_LINE_BYTES} bytes of a line code: {name!r} appears "
                  f"as {cut(name, WATCH_LINE_BYTES).decode('utf-8', 'ignore')!r}.", file=sys.stderr)
    for what, hint in (("stop", ""), ("direction", " Shorten it with --direction.")):
        if len(out[what].encode("utf-8")) > WATCH_NAME_BYTES:
            print(f"Warning: the watch shows {WATCH_NAME_BYTES} bytes of a name: the {what} "
                  f"{out[what]!r} will be cut.{hint}", file=sys.stderr)
    out["firstDay"] = ymd(first)
    out["days"] = "".join(letters)
    out["utcOffsets"] = utc_offsets(tz, first, last)
    out["patterns"] = []
    for times in patterns:
        item = {"t": [s for s, _ in times]}
        if any(l for _, l in times):
            item["l"] = [l for _, l in times]
        out["patterns"].append(item)
    return out


def find_stops(feed, query):
    """Every stop whose name contains the text, or whose id or code is the text."""
    stops = {s["stop_id"]: s for s in feed.rows("stops.txt")}
    q = fold(query)
    names = {}
    for sid, stop in stops.items():
        if query in (sid, stop.get("stop_code", "")) or (q and q in fold(stop["stop_name"])):
            names.setdefault(stop["stop_name"], []).append(sid)
    return sorted(names.items())


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("gtfs", help="GTFS feed: a .zip file or a folder")
    parser.add_argument("--find-stop", metavar="TEXT", help="list stops whose name contains TEXT, then stop")
    parser.add_argument("--line", action="append", default=[],
                        help="line short name, as on the bus (C3). Repeat for variants or other "
                             "lines serving the same stops; the first is the main one")
    parser.add_argument("--from", dest="origin", help="boarding stop: part of its name, or its id")
    parser.add_argument("--to", dest="dest", help="a later stop, which sets the direction")
    parser.add_argument("--direction", help="direction shown on the watch (default: the --to stop)")
    parser.add_argument("--line-color", help="badge colour, six hex digits (default: the feed's)")
    parser.add_argument("--mode", choices=["bus", "tram", "metro", "train", "ferry"],
                        help="icon (default: from the feed's route type)")
    parser.add_argument("--timezone", metavar="ZONE",
                        help="time zone of the network, like Europe/Paris (default: the feed's)")
    parser.add_argument("--start", help="first day, YYYY-MM-DD, or +N for N days from today (default: today)")
    parser.add_argument("--days", type=int, default=60, help="days to cover (default: 60)")
    parser.add_argument("--out", help="output file (default: stdout)")
    parser.add_argument("--return-out", metavar="FILE",
                        help="also write the way back, boarding at the --to stop towards the "
                             "--from stop (copy it to the watch as timetable-return.json)")
    args = parser.parse_args(argv)

    feed = Feed(args.gtfs)
    if args.find_stop:
        for name, ids in find_stops(feed, args.find_stop):
            print(f"{name}  (ids: {', '.join(sorted(ids))})")
        return 0
    if not (args.line and args.origin and args.dest):
        parser.error("--line, --from and --to are needed (or --find-stop)")
    if not 1 <= args.days <= 366:
        parser.error("--days must be between 1 and 366")

    if args.return_out and not args.out:
        parser.error("--return-out needs --out")

    try:
        if args.start and args.start[0] == "+" and args.start[1:].isdigit():
            start = dt.date.today() + dt.timedelta(days=int(args.start[1:]))
        else:
            start = dt.date.fromisoformat(args.start) if args.start else dt.date.today()
        if not 1971 <= start.year <= 2200:
            raise ValueError(args.start)
    except (ValueError, OverflowError):
        parser.error(f"--start must be a date like 2026-12-21, or +3 for in three days, not {args.start!r}")
    if args.return_out and same_file(args.out, args.return_out):
        parser.error("--out and --return-out must be two different files")

    # Both directions are built and checked before either file is replaced.
    tables = [(build(feed, args.line, args.origin, args.dest, start, args.days,
                     args.direction, args.line_color, args.mode, args.timezone), args.out)]
    if args.return_out:
        tables.append((build(feed, args.line, args.dest, args.origin, start, args.days,
                             None, args.line_color, args.mode, args.timezone), args.return_out))
    write_tables(tables)
    return 0


def same_file(a, b):
    a, b = os.path.realpath(a), os.path.realpath(b)
    return os.path.normcase(a) == os.path.normcase(b) or \
        (os.path.exists(a) and os.path.exists(b) and os.path.samefile(a, b))


def render(table):
    """The file's text and a one-line summary; refuses a file too big for the watch."""
    text = json.dumps(table, ensure_ascii=False, separators=(",", ":")) + "\n"
    size = len(text.encode("utf-8"))
    if size > MAX_FILE_BYTES:
        raise SystemExit(f"The timetable takes {size} bytes; the watch reads up to "
                         f"{MAX_FILE_BYTES}. Use fewer --days.")
    eve = getattr(table, "eve", False)
    per_day = [len(p["t"]) for p in table["patterns"][1 if eve else 0:]] or \
        [len(p["t"]) for p in table["patterns"]]
    first = dt.date(table["firstDay"] // 10000, table["firstDay"] // 100 % 100, table["firstDay"] % 100)
    covered = len(table["days"])
    if eve:  # the night before is in the file, but is not a day the rider asked for
        first += dt.timedelta(days=1)
        covered -= 1
    if per_day:
        service = f"{len(per_day)} day types, {min(per_day)}-{max(per_day)} departures a day"
    else:
        service = "no departures (no service on these days)"
    return text, (f"{table['line']} {table['stop']} -> {table['direction']}: {covered} "
                  f"days from {first}{' (and the night before)' if eve else ''}, {service}, {size} bytes")


def write_tables(tables):
    """Write every (table, path) or none: a failure leaves the files as they were."""
    rendered = []
    for table, out in tables:
        if out:
            out = os.path.realpath(out)  # write through a link, not over it
            if os.path.isdir(out):
                raise SystemExit(f"Cannot write the timetable: {out} is a folder.")
        rendered.append((render(table), out))

    def direct(out):  # a pipe or a device takes the text as it is
        return out and os.path.exists(out) and not os.path.isfile(out)

    temporary, replaced = [], []  # replaced: (path, bytes it held, or None when it did not exist)
    try:
        for (text, _), out in rendered:
            if out and not direct(out):
                os.makedirs(os.path.dirname(out), exist_ok=True)
                temporary.append(out + ".tmp")
                with open(out + ".tmp", "w", encoding="utf-8") as f:
                    f.write(text)
        for (text, _), out in rendered:
            if out and not direct(out):
                old = None
                if os.path.exists(out):
                    with open(out, "rb") as f:
                        old = f.read()
                os.replace(out + ".tmp", out)
                replaced.append((out, old))
    except OSError as exc:
        for path, old in replaced:  # put back what was there
            try:
                if old is None:
                    os.remove(path)
                else:
                    with open(path, "wb") as f:
                        f.write(old)
            except OSError:
                pass
        for path in temporary:
            if os.path.exists(path):
                os.remove(path)
        raise SystemExit(f"Cannot write the timetable: {exc}")
    for (text, summary), out in rendered:
        if not out:
            sys.stdout.write(text)
        elif direct(out):
            with open(out, "w", encoding="utf-8") as f:
                f.write(text)
        print(summary, file=sys.stderr)


def write_table(table, out):
    write_tables([(table, out)])


if __name__ == "__main__":
    sys.exit(main())

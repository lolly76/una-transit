"""Tests for tools/make_timetable.py.  Run: python3 -m unittest discover tools/tests"""
import contextlib
import datetime as dt
import io
import json
import os
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import make_timetable as mt  # noqa: E402
from mini_gtfs import make, write  # noqa: E402


def feed_with(folder, trips, stop_times, calendar=None, calendar_dates=None, routes=None,
              frequencies=None, stops=None, feed_info=None):
    write(folder, "agency.txt", ["agency_id", "agency_name", "agency_url", "agency_timezone"],
          [["A", "Test", "https://example.org", "Europe/Paris"]])
    write(folder, "routes.txt", ["route_id", "route_short_name", "route_type", "route_color"],
          routes or [["R1", "C3", "3", "3FA435"], ["R2", "C3b", "3", ""]])
    write(folder, "stops.txt", ["stop_id", "stop_name", "location_type", "parent_station"],
          stops or [["1", "P. de Justice", "", ""], ["2", "Gares", "", ""], ["3", "Amiral Mouchez", "", ""],
                    ["4", "Hôtel de Ville", "", ""]])
    write(folder, "trips.txt", ["route_id", "service_id", "trip_id"], trips)
    write(folder, "stop_times.txt",
          ["trip_id", "arrival_time", "departure_time", "stop_id", "stop_sequence", "pickup_type",
           "drop_off_type"], [row + [""] * (7 - len(row)) for row in stop_times])
    if feed_info:
        write(folder, "feed_info.txt", ["feed_publisher_name", "feed_start_date", "feed_end_date"], [feed_info])
    if calendar:
        write(folder, "calendar.txt",
              ["service_id", "monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday",
               "start_date", "end_date"], calendar)
    if calendar_dates:
        write(folder, "calendar_dates.txt", ["service_id", "date", "exception_type"], calendar_dates)
    if frequencies:
        write(folder, "frequencies.txt",
              ["trip_id", "start_time", "end_time", "headway_secs", "exact_times"], frequencies)
    return mt.Feed(folder)


def hhmm(seconds):
    return f"{seconds // 3600:02d}:{seconds // 60 % 60:02d}:{seconds % 60:02d}"


EVERY_DAY = [["WK", "1", "1", "1", "1", "1", "1", "1", "20260101", "20271231"]]


MONDAY = dt.date(2026, 12, 21)


class BuildTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = self.tmp.name

    def tearDown(self):
        self.tmp.cleanup()

    def basic_feed(self):
        return feed_with(
            self.dir,
            trips=[["R1", "WK", "a"], ["R1", "WK", "b"], ["R2", "WK", "c"], ["R1", "WE", "d"],
                   ["R1", "WK", "back"], ["R1", "WK", "nopick"]],
            stop_times=[
                ["a", "08:00:00", "08:00:00", "1", "1", ""], ["a", "08:05:00", "08:05:00", "3", "2", ""],
                ["b", "25:10:00", "25:10:00", "1", "1", "0"], ["b", "25:15:00", "25:15:00", "3", "2", ""],
                ["c", "08:30:00", "08:30:00", "1", "1", ""], ["c", "08:35:00", "08:35:00", "3", "2", ""],
                ["d", "10:00:00", "10:00:00", "1", "1", ""], ["d", "10:05:00", "10:05:00", "3", "2", ""],
                # The other direction: Amiral Mouchez first.
                ["back", "09:00:00", "09:00:00", "3", "1", ""], ["back", "09:05:00", "09:05:00", "1", "2", ""],
                # No boarding allowed at P. de Justice.
                ["nopick", "11:00:00", "11:00:00", "1", "1", "1"], ["nopick", "11:05:00", "11:05:00", "3", "2", ""],
            ],
            calendar=[["WK", "1", "1", "1", "1", "1", "0", "0", "20260101", "20271231"],
                      ["WE", "0", "0", "0", "0", "0", "1", "1", "20260101", "20271231"]],
            calendar_dates=[["WK", "20261225", "2"], ["WE", "20261225", "1"]],
        )

    def test_one_direction_with_variant_and_after_midnight(self):
        table = mt.build(self.basic_feed(), ["C3", "C3b"], "justice", "mouchez", MONDAY, 7)
        self.assertEqual(table["schema"], 1)
        self.assertEqual(table["line"], "C3")
        self.assertEqual(table["lines"], ["C3", "C3b"])
        self.assertNotIn("lineColors", table)  # the variant has no colour of its own
        self.assertEqual(table["mode"], "bus")
        self.assertEqual(table["lineColor"], "3FA435")
        self.assertEqual(table["stop"], "P. de Justice")
        self.assertEqual(table["direction"], "Amiral Mouchez")
        self.assertEqual(table["firstDay"], 20261221)
        # Mon-Thu weekday, Christmas Friday on the weekend service, then Sat, Sun.
        self.assertEqual(table["days"], "aaaabbb")
        weekday = table["patterns"][0]
        self.assertEqual(weekday["t"], [8 * 3600, 8 * 3600 + 1800, 25 * 3600 + 600])
        self.assertEqual(weekday["l"], [0, 1, 0])
        self.assertEqual(table["patterns"][1], {"t": [10 * 3600]})

    def test_utc_offsets_cover_the_range(self):
        table = mt.build(self.basic_feed(), ["C3"], "justice", "mouchez", dt.date(2027, 3, 20), 14)
        offsets = table["utcOffsets"]
        self.assertEqual([o[1] for o in offsets], [3600, 7200])
        self.assertEqual(offsets[1][0], int(dt.datetime(2027, 3, 28, 1, tzinfo=dt.timezone.utc).timestamp()))

    def test_without_the_variant_line(self):
        table = mt.build(self.basic_feed(), ["C3"], "justice", "mouchez", MONDAY, 1)
        self.assertNotIn("lines", table)
        self.assertEqual(table["patterns"][0], {"t": [8 * 3600, 25 * 3600 + 600]})

    def test_wrong_direction_and_unknown_names(self):
        feed = self.basic_feed()
        with self.assertRaises(SystemExit):
            mt.build(feed, ["C9"], "justice", "mouchez", MONDAY, 7)
        with self.assertRaises(SystemExit):
            mt.build(feed, ["C3"], "nowhere", "mouchez", MONDAY, 7)
        table = mt.build(feed, ["C3"], "mouchez", "justice", MONDAY, 1)
        self.assertEqual(table["patterns"][0]["t"], [9 * 3600])

    def test_feed_ended_before_start(self):
        with self.assertRaises(SystemExit):
            mt.build(self.basic_feed(), ["C3"], "justice", "mouchez", dt.date(2028, 1, 1), 3)

    def test_no_service_day_and_direction_label(self):
        feed = self.basic_feed()
        # No weekend service on Saturday 26 December.
        write(self.dir, "calendar_dates.txt", ["service_id", "date", "exception_type"],
              [["WE", "20261226", "2"]])
        table = mt.build(feed, ["C3"], "justice", "mouchez", MONDAY, 7, direction="Home")
        self.assertEqual(table["days"], "aaaaa.b")
        self.assertEqual(table["direction"], "Home")

    def test_find_stop_ignores_accents_and_case(self):
        self.basic_feed()
        self.assertEqual(mt.find_stops(mt.Feed(self.dir), "HOTEL"), [("Hôtel de Ville", ["4"])])

    def dense_feed(self, count):
        trips, stop_times = [], []
        for i in range(count):
            t = 5 * 3600 + 60 * i
            trips.append(["R1", "WK", f"t{i}"])
            stop_times += [[f"t{i}", hhmm(t), hhmm(t), "1", "1", ""],
                           [f"t{i}", hhmm(t + 300), hhmm(t + 300), "3", "2", ""]]
        return feed_with(self.dir, trips=trips, stop_times=stop_times, calendar=EVERY_DAY)

    def test_400_departures_a_day_fit(self):
        table = mt.build(self.dense_feed(400), ["C3"], "Justice", "Mouchez", MONDAY, 1)
        self.assertEqual(len(table["patterns"][0]["t"]), 400)

    def test_401_departures_a_day_are_refused_not_cut(self):
        with self.assertRaises(SystemExit) as ctx:
            mt.build(self.dense_feed(401), ["C3"], "Justice", "Mouchez", MONDAY, 1)
        message = str(ctx.exception)
        self.assertIn("2026-12-21", message)
        self.assertIn("401", message)
        self.assertIn("400", message)

    def frequency_feed(self, exact):
        # One template trip: first stop 08:00, the boarding stop five minutes later.
        # Repeated every 10 min from 08:00 to 09:00; plus an ordinary trip at 10:05.
        return feed_with(
            self.dir,
            trips=[["R1", "WK", "f"], ["R1", "WK", "plain"]],
            stop_times=[["f", "08:00:00", "08:00:00", "2", "1", ""],
                        ["f", "08:05:00", "08:05:00", "1", "2", ""],
                        ["f", "08:12:00", "08:12:00", "3", "3", ""],
                        ["plain", "10:05:00", "10:05:00", "1", "1", ""],
                        ["plain", "10:12:00", "10:12:00", "3", "2", ""]],
            calendar=EVERY_DAY,
            frequencies=[["f", "08:00:00", "09:00:00", "600", exact]])

    def test_fixed_frequencies_are_expanded(self):
        table = mt.build(self.frequency_feed("1"), ["C3"], "Justice", "Mouchez", MONDAY, 1)
        expected = [8 * 3600 + 300 + 600 * i for i in range(6)] + [10 * 3600 + 300]
        self.assertEqual(table["patterns"][0]["t"], expected)  # 08:05 to 08:55, then 10:05

    def test_estimated_frequencies_are_left_out_with_a_warning(self):
        for exact in ("0", ""):
            err = io.StringIO()
            with contextlib.redirect_stderr(err):
                table = mt.build(self.frequency_feed(exact), ["C3"], "Justice", "Mouchez", MONDAY, 1)
            self.assertEqual(table["patterns"][0]["t"], [10 * 3600 + 300], exact)
            self.assertIn("08:00 to 09:00", err.getvalue())
            self.assertIn("left out", err.getvalue())

    def test_no_service_window_writes_both_files(self):
        make(self.dir, every=30)
        out = os.path.join(self.dir, "out.json")
        back = os.path.join(self.dir, "back.json")
        err = io.StringIO()
        with contextlib.redirect_stderr(err):
            status = mt.main([self.dir, "--line", "T1", "--from", "G", "--to", "P",
                              "--start", "2019-12-01", "--days", "1", "--out", out, "--return-out", back])
        self.assertEqual(status, 0)
        for path in (out, back):
            with open(path, encoding="utf-8") as f:
                table = json.load(f)
            self.assertEqual((table["days"], table["patterns"]), (".", []))
        self.assertEqual(err.getvalue().count("no departures"), 2)

    def test_mini_feed_end_to_end(self):
        make(self.dir, every=30)
        out = os.path.join(self.dir, "timetable.json")
        mt.main([self.dir, "--line", "T1", "--line", "T1b", "--from", "Gare", "--to", "Plage",
                 "--start", "2026-12-21", "--days", "3", "--out", out])
        with open(out, encoding="utf-8") as f:
            table = json.load(f)
        self.assertEqual(table["mode"], "tram")
        self.assertEqual(table["days"], "aaa")
        self.assertEqual(len(table["patterns"][0]["t"]), 48)
        self.assertIn(1, table["patterns"][0]["l"])
        self.assertEqual(table["lineColors"], ["E2001A", "0072BC"])

    def test_return_file_boards_at_the_other_end(self):
        make(self.dir, every=30)
        out = os.path.join(self.dir, "timetable.json")
        back = os.path.join(self.dir, "timetable-return.json")
        mt.main([self.dir, "--line", "T1", "--from", "Gare", "--to", "Plage", "--direction", "Beach",
                 "--start", "2026-12-21", "--days", "2", "--out", out, "--return-out", back])
        with open(out, encoding="utf-8") as f:
            there = json.load(f)
        with open(back, encoding="utf-8") as f:
            home = json.load(f)
        self.assertEqual((there["stop"], there["direction"]), ("Gare", "Beach"))
        # The label set for the way there is not reused for the way back.
        self.assertEqual((home["stop"], home["direction"]), ("Plage", "Gare"))
        self.assertEqual(home["days"], "aa")

    def test_return_out_needs_out(self):
        make(self.dir, every=30)
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            mt.main([self.dir, "--line", "T1", "--from", "Gare", "--to", "Plage",
                     "--return-out", os.path.join(self.dir, "back.json")])


    # ---- Trips the timetable must not promise -------------------------------------------

    def one_trip(self, rows, **kw):
        """A feed with trip 'a' made of rows (time, stop, pickup, drop_off), every day."""
        times = [["a", t, t, stop, str(i + 1), pick, drop] for i, (t, stop, pick, drop) in enumerate(rows)]
        times += [["z", "12:00:00", "12:00:00", "1", "1"], ["z", "12:10:00", "12:10:00", "3", "2"]]
        return feed_with(self.dir, trips=[["R1", "WK", "a"], ["R1", "WK", "z"]], stop_times=times,
                         calendar=EVERY_DAY, **kw)

    def times_of(self, feed, origin="Justice", dest="Mouchez", start=MONDAY, days=1):
        self.err = io.StringIO()
        with contextlib.redirect_stderr(self.err):
            table = mt.build(feed, ["C3"], origin, dest, start, days)
        return [hhmm(t)[:5] for t in table["patterns"][0]["t"]]

    def test_on_request_boarding_or_alighting_is_left_out(self):
        for pick, drop, kept in (("0", "0", True), ("", "", True), ("1", "0", False), ("0", "1", False),
                                 ("2", "0", False), ("3", "0", False), ("0", "2", False), ("0", "3", False)):
            feed = self.one_trip([("08:00:00", "1", pick, ""), ("08:10:00", "3", "", drop)])
            self.assertEqual(self.times_of(feed), ["08:00", "12:00"] if kept else ["12:00"], (pick, drop))
            self.assertEqual("on request" in self.err.getvalue(), "2" in pick + drop or "3" in pick + drop)

    def test_only_on_request_is_an_error_that_says_so(self):
        feed = feed_with(self.dir, trips=[["R1", "WK", "a"]], calendar=EVERY_DAY,
                         stop_times=[["a", "08:00:00", "08:00:00", "1", "1", "2"],
                                     ["a", "08:10:00", "08:10:00", "3", "2", ""]])
        with self.assertRaises(SystemExit) as raised, contextlib.redirect_stderr(io.StringIO()):
            mt.build(feed, ["C3"], "Justice", "Mouchez", MONDAY, 1)
        self.assertIn("on request", str(raised.exception))

    def test_a_looping_trip_gives_every_boarding_that_reaches_the_destination(self):
        feed = self.one_trip([("08:00:00", "1", "", ""), ("08:10:00", "3", "", ""),
                              ("08:20:00", "1", "", ""), ("08:30:00", "3", "", ""),
                              ("08:40:00", "1", "", "")])  # the last call reaches nothing
        self.assertEqual(self.times_of(feed), ["08:00", "08:20", "12:00"])

    def test_no_time_at_the_boarding_stop_is_left_out_with_a_warning(self):
        feed = self.one_trip([("07:50:00", "2", "", ""), ("", "1", "", ""), ("08:10:00", "3", "", "")])
        self.assertEqual(self.times_of(feed), ["12:00"])
        self.assertIn("1 trips have no time at the boarding stop", self.err.getvalue())
        feed = feed_with(self.dir, trips=[["R1", "WK", "a"]], calendar=EVERY_DAY,
                         stop_times=[["a", "", "", "1", "1"], ["a", "08:10:00", "08:10:00", "3", "2"]])
        with self.assertRaises(SystemExit) as raised, contextlib.redirect_stderr(io.StringIO()):
            mt.build(feed, ["C3"], "Justice", "Mouchez", MONDAY, 1)
        self.assertIn("no time at this boarding stop", str(raised.exception))

    def test_times_past_48_hours_are_left_out_with_a_warning(self):
        feed = self.one_trip([("48:00:00", "1", "", ""), ("48:10:00", "3", "", "")])
        with contextlib.redirect_stderr(io.StringIO()) as self.err:
            table = mt.build(feed, ["C3"], "Justice", "Mouchez", MONDAY, 1)
        # The limit itself is read. Sunday's 48:00 comes first, as the night before.
        self.assertEqual([p["t"] for p in table["patterns"]], [[172800], [43200, 172800]])
        self.assertNotIn("48 hours", self.err.getvalue())
        feed = self.one_trip([("48:00:01", "1", "", ""), ("49:10:00", "3", "", "")])
        self.assertEqual(self.times_of(feed), ["12:00"])
        self.assertIn("1 departures leave more than 48 hours", self.err.getvalue())

    # ---- Stops and lines ------------------------------------------------------------------

    def test_an_ambiguous_stop_name_is_refused_and_an_exact_one_wins(self):
        stops = [["1", "Gare", "", ""], ["1b", "Gare", "", ""], ["2", "Gare Routière", "", ""],
                 ["3", "Plage", "", ""]]
        feed = feed_with(self.dir, calendar=EVERY_DAY, stops=stops,
                         trips=[["R1", "WK", "a"], ["R1", "WK", "b"], ["R1", "WK", "c"]],
                         stop_times=[["a", "08:00:00", "08:00:00", "1", "1"], ["a", "08:10:00", "08:10:00", "3", "2"],
                                     ["b", "09:00:00", "09:00:00", "1b", "1"], ["b", "09:10:00", "09:10:00", "3", "2"],
                                     ["c", "10:00:00", "10:00:00", "2", "1"], ["c", "10:10:00", "10:10:00", "3", "2"]])
        # The exact name: both sides of the road, not the bus station.
        self.assertEqual(self.times_of(feed, "gare", "Plage"), ["08:00", "09:00"])
        self.assertEqual(self.times_of(feed, "Routiere", "Plage"), ["10:00"])
        self.assertEqual(self.times_of(feed, "2", "Plage"), ["10:00"])  # by id
        with self.assertRaises(SystemExit) as raised:
            mt.build(feed, ["C3"], "Gar", "Plage", MONDAY, 1)
        self.assertIn("Gare, Gare Routière", str(raised.exception))
        self.assertEqual([name for name, _ in mt.find_stops(feed, "gar")], ["Gare", "Gare Routière"])

    def test_every_line_asked_for_must_exist(self):
        make(self.dir, every=30)
        feed = mt.Feed(self.dir)
        for lines, missing in ((["T9", "T1b"], "T9"), (["T1", "T1x"], "T1x")):
            with self.assertRaises(SystemExit) as raised:
                mt.build(feed, lines, "Gare", "Plage", MONDAY, 1)
            self.assertIn(f"No route named {missing}.", str(raised.exception))

    # ---- The period ------------------------------------------------------------------------

    def seasonal_feed(self, feed_info=None):
        return feed_with(
            self.dir, trips=[["R1", "S", "a"], ["R2", "LONG", "other"]], feed_info=feed_info,
            stop_times=[["a", "08:00:00", "08:00:00", "1", "1"], ["a", "08:10:00", "08:10:00", "3", "2"],
                        ["other", "09:00:00", "09:00:00", "1", "1"], ["other", "09:10:00", "09:10:00", "3", "2"]],
            calendar=[["S", "1", "1", "1", "1", "1", "1", "1", "20270101", "20270110"],
                      ["LONG", "1", "1", "1", "1", "1", "1", "1", "20260101", "20270331"]])

    def test_the_period_stops_where_the_feed_stops_for_these_lines(self):
        err = io.StringIO()
        with contextlib.redirect_stderr(err):
            table = mt.build(self.seasonal_feed(), ["C3"], "Justice", "Mouchez", MONDAY, 60)
        self.assertEqual(table["days"], "." * 11 + "a" * 10)  # no trailing "no service" days
        self.assertIn("ends on 2027-01-10", err.getvalue())
        self.assertIn("starts on 2027-01-01", err.getvalue())
        with contextlib.redirect_stderr(io.StringIO()):
            table = mt.build(self.seasonal_feed(["x", "20261201", "20270105"]), ["C3"], "Justice",
                             "Mouchez", MONDAY, 60)
        self.assertEqual(table["days"], "." * 11 + "a" * 5)
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            mt.build(self.seasonal_feed(), ["C3"], "Justice", "Mouchez", dt.date(2027, 1, 11), 5)

    def test_the_night_before_the_first_day_is_kept(self):
        # Trip b leaves at 25:10 on weekdays: 01:10 on Tuesday belongs to Monday's service.
        table = mt.build(self.basic_feed(), ["C3"], "justice", "mouchez", MONDAY + dt.timedelta(days=1), 2)
        self.assertEqual(table["firstDay"], 20261221)
        self.assertEqual(table["days"], "abb")
        self.assertEqual(table["patterns"][0], {"t": [25 * 3600 + 600]})  # Monday: its night only
        self.assertEqual(table["patterns"][1]["t"], [8 * 3600, 25 * 3600 + 600])
        self.assertLessEqual(table["utcOffsets"][0][0], int(dt.datetime(2026, 12, 20, 23).timestamp()))
        # Nothing runs on Sunday night: Monday stays the first day.
        self.assertEqual(mt.build(self.basic_feed(), ["C3"], "justice", "mouchez", MONDAY, 1)["days"], "a")

    # ---- Writing the files -----------------------------------------------------------------

    def run_main(self, *args):
        err = io.StringIO()
        try:
            with contextlib.redirect_stderr(err):
                return mt.main([self.dir, "--line", "T1", "--start", "2026-12-21", "--days", "2", *args]), err.getvalue()
        except SystemExit as exc:
            return exc.code, err.getvalue() + str(exc.code)

    def test_a_failed_return_leaves_both_files_as_they_were(self):
        make(self.dir, every=30)
        out, back = os.path.join(self.dir, "out.json"), os.path.join(self.dir, "back.json")
        for path in (out, back):
            with open(path, "w") as f:
                f.write("old " + path)
        # Remove every trip of the way back.
        path = os.path.join(self.dir, "trips.txt")
        with open(path, encoding="utf-8") as f:
            rows = [line for line in f if not line.rstrip().endswith(",1")]
        with open(path, "w", encoding="utf-8") as f:
            f.writelines(rows)
        status, text = self.run_main("--from", "Gare", "--to", "Plage", "--out", out, "--return-out", back)
        self.assertNotEqual(status, 0)
        for path in (out, back):
            with open(path) as f:
                self.assertEqual(f.read(), "old " + path)
        self.assertEqual([n for n in os.listdir(self.dir) if n.endswith(".tmp")], [])

    def test_the_two_outputs_must_be_different_files(self):
        make(self.dir, every=30)
        out = os.path.join(self.dir, "both.json")
        with open(out, "w") as f:
            f.write("old")
        for other in (out, os.path.join(self.dir, "sub", "..", "both.json")):
            status, text = self.run_main("--from", "Gare", "--to", "Plage", "--out", out, "--return-out", other)
            self.assertEqual(status, 2)
            self.assertIn("two different files", text)
            with open(out) as f:
                self.assertEqual(f.read(), "old")

    def test_a_bad_start_date_is_an_ordinary_error(self):
        make(self.dir, every=30)
        err = io.StringIO()
        with self.assertRaises(SystemExit) as raised, contextlib.redirect_stderr(err):
            mt.main([self.dir, "--line", "T1", "--from", "Gare", "--to", "Plage", "--start", "21/12/2026"])
        self.assertEqual(raised.exception.code, 2)
        self.assertIn("--start must be a date like", err.getvalue())
        out = os.path.join(self.dir, "later.json")
        with contextlib.redirect_stderr(io.StringIO()):
            mt.main([self.dir, "--line", "T1", "--from", "Gare", "--to", "Plage", "--start", "+3", "--days", "1",
                     "--out", out])
        with open(out, encoding="utf-8") as f:
            self.assertEqual(json.load(f)["firstDay"], mt.ymd(dt.date.today() + dt.timedelta(days=3)))


    # ---- Reading the feed --------------------------------------------------------------------

    def test_a_path_that_is_not_a_feed_says_so(self):
        for args in (["--line", "T1", "--from", "Gare", "--to", "Plage"], ["--find-stop", "gare"]):
            with self.assertRaises(SystemExit) as raised:
                mt.main([os.path.join(self.dir, "nope.zip"), *args])
            self.assertIn("No GTFS feed at", str(raised.exception))
        make(self.dir, every=30)
        os.remove(os.path.join(self.dir, "trips.txt"))
        with self.assertRaises(SystemExit) as raised:
            mt.Feed(self.dir)
        self.assertIn("trips.txt missing", str(raised.exception))
        self.assertIn("stops.txt", str(raised.exception))  # what the folder does hold
        not_zip = os.path.join(self.dir, "stops.txt")
        with self.assertRaises(SystemExit) as raised:
            mt.Feed(not_zip)
        self.assertIn("is not a zip file", str(raised.exception))

    def test_a_zip_with_its_tables_in_one_folder_is_read(self):
        make(self.dir, every=30)
        for prefix in ("", "gtfs/"):
            path = os.path.join(self.dir, f"feed{len(prefix)}.zip")
            with zipfile.ZipFile(path, "w") as z:
                for name in os.listdir(self.dir):
                    if name.endswith(".txt"):
                        z.write(os.path.join(self.dir, name), prefix + name)
            table = mt.build(mt.Feed(path), ["T1"], "Gare", "Plage", MONDAY, 1)
            self.assertEqual(len(table["patterns"][0]["t"]), 32, prefix)

    def test_malformed_values_are_one_line_errors(self):
        def error(**kw):
            good = dict(trips=[["R1", "WK", "a"]], calendar=EVERY_DAY,
                        stop_times=[["a", "08:00:00", "08:00:00", "1", "1"], ["a", "08:10:00", "08:10:00", "3", "2"]])
            good.update(kw)
            with self.assertRaises(SystemExit) as raised, contextlib.redirect_stderr(io.StringIO()):
                mt.build(feed_with(self.dir, **good), ["C3"], "Justice", "Mouchez", MONDAY, 1)
            return str(raised.exception)

        self.assertEqual(error(stop_times=[["a", "08:00", "08:00", "1", "1"], ["a", "08:10:00", "08:10:00", "3", "2"]]),
                         "stop_times.txt line 2 (trip a): departure_time '08:00' is not a time like 08:05:00.")
        self.assertIn("stop_times.txt line 3 (trip a): stop_sequence 'x' is not a whole number",
                      error(stop_times=[["a", "08:00:00", "08:00:00", "1", "1"], ["a", "08:10:00", "08:10:00", "3", "x"]]))
        self.assertIn("calendar.txt line 2: end_date '2027-12-31' is not a date like 20261221",
                      error(calendar=[["WK", "1", "1", "1", "1", "1", "1", "1", "20260101", "2027-12-31"]]))
        self.assertIn("calendar_dates.txt line 2: date 'soon'",
                      error(calendar_dates=[["WK", "soon", "1"]]))
        # A required column that is not there.
        write(self.dir, "stop_times.txt", ["trip_id", "departure_time", "stop_id"], [["a", "08:00:00", "1"]])
        with self.assertRaises(SystemExit) as raised:
            mt.build(mt.Feed(self.dir), ["C3"], "Justice", "Mouchez", MONDAY, 1)
        self.assertEqual(str(raised.exception), "stop_times.txt: the column stop_sequence is missing.")

    def test_a_feed_without_a_time_zone_needs_the_option(self):
        feed = self.one_trip([("08:00:00", "1", "", ""), ("08:10:00", "3", "", "")])
        write(self.dir, "agency.txt", ["agency_id", "agency_name"], [["A", "Test"]])
        with self.assertRaises(SystemExit) as raised:
            mt.build(feed, ["C3"], "Justice", "Mouchez", MONDAY, 1)
        self.assertIn("--timezone", str(raised.exception))
        table = mt.build(feed, ["C3"], "Justice", "Mouchez", MONDAY, 1, timezone="Europe/Paris")
        self.assertEqual(table["utcOffsets"][0][1], 3600)

    # ---- Lines, stations, icons, colours -----------------------------------------------------

    def named_routes(self, routes, header=("route_id", "route_short_name", "route_long_name", "route_type",
                                           "route_color", "route_text_color")):
        feed = self.one_trip([("08:00:00", "1", "", ""), ("08:10:00", "3", "", "")])
        write(self.dir, "routes.txt", list(header), routes)
        return feed

    def test_a_line_is_found_by_its_long_name_or_its_id(self):
        feed = self.named_routes([["R1", "", "Tram T1", "0", "", ""], ["R2", "", "Tram T2", "0", "", ""]])
        for name in ("Tram T1", "R1"):
            with contextlib.redirect_stderr(io.StringIO()):
                self.assertEqual(mt.build(feed, [name], "Justice", "Mouchez", MONDAY, 1)["line"], name)
        with self.assertRaises(SystemExit) as raised:
            mt.build(feed, ["T1"], "Justice", "Mouchez", MONDAY, 1)
        self.assertIn("Lines in this feed: Tram T1, Tram T2", str(raised.exception))

    def test_a_station_given_by_its_id_stands_for_its_platforms(self):
        stops = [["SG", "Gare", "1", ""], ["1", "Gare quai A", "", "SG"], ["3", "Plage", "", ""]]
        feed = feed_with(self.dir, trips=[["R1", "WK", "a"]], calendar=EVERY_DAY, stops=stops,
                         stop_times=[["a", "08:00:00", "08:00:00", "1", "1"], ["a", "08:10:00", "08:10:00", "3", "2"]])
        for query in ("SG", "Gare"):
            self.assertEqual(self.times_of(feed, query, "Plage"), ["08:00"], query)

    def test_extended_route_types_get_their_icon(self):
        for code, mode in ((0, "tram"), (3, "bus"), (12, "train"), (100, "train"), (109, "train"), (401, "metro"),
                           (700, "bus"), (715, "bus"), (800, "bus"), (900, "tram"), (1000, "ferry"),
                           (1200, "ferry"), (1400, "tram"), (1700, "bus"), ("", "bus"), ("x", "bus")):
            self.assertEqual(mt.mode_of(code), mode, code)
        feed = self.named_routes([["R1", "C3", "", "900", "", ""]])
        self.assertEqual(mt.build(feed, ["C3"], "Justice", "Mouchez", MONDAY, 1)["mode"], "tram")

    def test_colours_must_be_six_hex_digits(self):
        feed = self.named_routes([["R1", "C3", "", "3", "green", "FFF"], ["R2", "C3b", "", "3", "#0072bc", ""]])
        write(self.dir, "trips.txt", ["route_id", "service_id", "trip_id"],
              [["R1", "WK", "a"], ["R2", "WK", "z"]])
        err = io.StringIO()
        with contextlib.redirect_stderr(err):
            table = mt.build(feed, ["C3", "C3b"], "Justice", "Mouchez", MONDAY, 1)
        self.assertNotIn("lineColor", table)
        self.assertNotIn("lineTextColor", table)
        self.assertEqual(table["lineColors"], ["", "0072BC"])
        self.assertIn("route_color 'green'", err.getvalue())
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(mt.build(feed, ["C3"], "Justice", "Mouchez", MONDAY, 1, line_color="#3fa435")["lineColor"],
                             "3FA435")
        with self.assertRaises(SystemExit) as raised:
            mt.build(feed, ["C3"], "Justice", "Mouchez", MONDAY, 1, line_color="red")
        self.assertIn("--line-color must be six hex digits", str(raised.exception))

    def test_names_longer_than_the_watch_shows_are_flagged(self):
        feed = self.named_routes([["R1", "Express 12", "", "3", "", ""], ["R2", "Express 14", "", "3", "", ""]])
        long_name = "Centre Hospitalier Universitaire Nord - Entrée principale"
        err = io.StringIO()
        with contextlib.redirect_stderr(err):
            mt.build(feed, ["Express 12"], "Justice", "Mouchez", MONDAY, 1, direction=long_name)
        self.assertIn("'Express 12' appears as 'Express'", err.getvalue())
        self.assertIn("--direction", err.getvalue())
        with self.assertRaises(SystemExit) as raised:
            mt.build(feed, ["Express 12", "Express 14"], "Justice", "Mouchez", MONDAY, 1)
        self.assertIn("cannot tell 'Express 14'", str(raised.exception))
        err = io.StringIO()
        with contextlib.redirect_stderr(err):
            mt.build(self.basic_feed(), ["C3", "C3b"], "justice", "mouchez", MONDAY, 1)
        self.assertEqual(err.getvalue(), "")  # nothing to say about ordinary names


    # ---- Found when the fixes were reviewed ----------------------------------------------------

    def test_find_stop_lists_every_name_that_contains_the_text(self):
        stops = [["1", "Justice", "", ""], ["2", "Palais de Justice", "", ""], ["3", "Justice Nord", "", ""]]
        feed = feed_with(self.dir, trips=[["R1", "WK", "a"]], calendar=EVERY_DAY, stops=stops,
                         stop_times=[["a", "08:00:00", "08:00:00", "1", "1"], ["a", "08:10:00", "08:10:00", "3", "2"]])
        self.assertEqual([name for name, _ in mt.find_stops(feed, "justice")],
                         ["Justice", "Justice Nord", "Palais de Justice"])
        self.assertEqual(mt.find_stops(feed, "2"), [("Palais de Justice", ["2"])])

    def test_two_boarding_stops_in_a_row_are_one_departure(self):
        stops = [["1", "Gare", "", ""], ["1b", "Gare", "", ""], ["3", "Plage", "", ""]]
        feed = feed_with(self.dir, trips=[["R1", "WK", "a"]], calendar=EVERY_DAY, stops=stops,
                         stop_times=[["a", "08:00:00", "08:00:00", "1", "1"], ["a", "08:02:00", "08:02:00", "1b", "2"],
                                     ["a", "08:10:00", "08:10:00", "3", "3"]])
        self.assertEqual(self.times_of(feed, "Gare", "Plage"), ["08:02"])  # the last call before the ride

    def test_feed_start_date_empties_the_days_before_it(self):
        feed = self.one_trip([("08:00:00", "1", "", ""), ("08:10:00", "3", "", "")],
                             feed_info=["x", "20261223", "20271231"])
        err = io.StringIO()
        with contextlib.redirect_stderr(err):
            table = mt.build(feed, ["C3"], "Justice", "Mouchez", MONDAY, 4)
        self.assertEqual(table["days"], "..aa")
        self.assertIn("starts on 2026-12-23", err.getvalue())

    def test_the_night_before_is_not_counted_as_a_day(self):
        table = mt.build(self.basic_feed(), ["C3"], "justice", "mouchez", MONDAY + dt.timedelta(days=1), 2)
        text, summary = mt.render(table)
        self.assertIn("2 days from 2026-12-22 (and the night before)", summary)
        self.assertNotIn("eve", text)
        plain = mt.build(self.basic_feed(), ["C3"], "justice", "mouchez", MONDAY, 2)
        self.assertIn("2 days from 2026-12-21,", mt.render(plain)[1])

    def test_a_write_that_fails_puts_the_first_file_back(self):
        make(self.dir, every=30)
        out, back = os.path.join(self.dir, "out.json"), os.path.join(self.dir, "backdir")
        with open(out, "w") as f:
            f.write("old")
        os.mkdir(back)
        status, text = self.run_main("--from", "Gare", "--to", "Plage", "--out", out, "--return-out", back)
        self.assertIn("is a folder", text)
        with open(out) as f:
            self.assertEqual(f.read(), "old")
        # A target that cannot be replaced once the first file is in place.
        tables = [(mt.build(mt.Feed(self.dir), ["T1"], "Gare", "Plage", MONDAY, 1), out),
                  (mt.build(mt.Feed(self.dir), ["T1"], "Plage", "Gare", MONDAY, 1), os.path.join(back, "x", "y.json"))]
        real_replace = os.replace

        def failing(src, dst):
            if dst.endswith("y.json"):
                raise PermissionError("locked")
            real_replace(src, dst)
        mt.os.replace = failing
        try:
            with self.assertRaises(SystemExit) as raised, contextlib.redirect_stderr(io.StringIO()):
                mt.write_tables(tables)
        finally:
            mt.os.replace = real_replace
        self.assertIn("Cannot write the timetable", str(raised.exception))
        with open(out) as f:
            self.assertEqual(f.read(), "old")
        leftovers = [n for _, _, names in os.walk(self.dir) for n in names if n.endswith(".tmp")]
        self.assertEqual(leftovers, [])

    def test_a_link_is_written_through(self):
        make(self.dir, every=30)
        real, link = os.path.join(self.dir, "real.json"), os.path.join(self.dir, "link.json")
        with open(real, "w") as f:
            f.write("old")
        os.symlink(real, link)
        status, _ = self.run_main("--from", "Gare", "--to", "Plage", "--out", link)
        self.assertEqual(status, 0)
        self.assertTrue(os.path.islink(link))
        with open(real, encoding="utf-8") as f:
            self.assertEqual(json.load(f)["stop"], "Gare")

    def test_a_table_that_is_not_utf8_or_csv_is_a_one_line_error(self):
        make(self.dir, every=30)
        with open(os.path.join(self.dir, "stops.txt"), "wb") as f:
            f.write("stop_id,stop_name\nG,H\xf4tel\n".encode("latin-1"))
        with self.assertRaises(SystemExit) as raised:
            mt.find_stops(mt.Feed(self.dir), "hotel")
        self.assertIn("stops.txt is not in UTF-8", str(raised.exception))
        feed = feed_with(self.dir, trips=[["R1", "WK", "a"]], calendar=EVERY_DAY,
                         stop_times=[["a", "08:00:0\u00b2", "08:00:0\u00b2", "1", "1"],
                                     ["a", "08:10:00", "08:10:00", "3", "2"]])
        with self.assertRaises(SystemExit) as raised:
            mt.build(feed, ["C3"], "Justice", "Mouchez", MONDAY, 1)
        self.assertIn("is not a time like", str(raised.exception))
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            mt.main([self.dir, "--line", "C3", "--from", "Justice", "--to", "Mouchez", "--start", "0001-01-01"])


if __name__ == "__main__":
    unittest.main()

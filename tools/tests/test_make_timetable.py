"""Tests for tools/make_timetable.py.  Run: python3 -m unittest discover tools/tests"""
import contextlib
import datetime as dt
import io
import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), ".."))
import make_timetable as mt  # noqa: E402
from mini_gtfs import make, write  # noqa: E402


def feed_with(folder, trips, stop_times, calendar=None, calendar_dates=None, routes=None):
    write(folder, "agency.txt", ["agency_id", "agency_name", "agency_url", "agency_timezone"],
          [["A", "Test", "https://example.org", "Europe/Paris"]])
    write(folder, "routes.txt", ["route_id", "route_short_name", "route_type", "route_color"],
          routes or [["R1", "C3", "3", "3FA435"], ["R2", "C3b", "3", ""]])
    write(folder, "stops.txt", ["stop_id", "stop_name", "location_type", "parent_station"],
          [["1", "P. de Justice", "", ""], ["2", "Gares", "", ""], ["3", "Amiral Mouchez", "", ""],
           ["4", "Hôtel de Ville", "", ""]])
    write(folder, "trips.txt", ["route_id", "service_id", "trip_id"], trips)
    write(folder, "stop_times.txt",
          ["trip_id", "arrival_time", "departure_time", "stop_id", "stop_sequence", "pickup_type"], stop_times)
    if calendar:
        write(folder, "calendar.txt",
              ["service_id", "monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday",
               "start_date", "end_date"], calendar)
    if calendar_dates:
        write(folder, "calendar_dates.txt", ["service_id", "date", "exception_type"], calendar_dates)
    return mt.Feed(folder)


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


if __name__ == "__main__":
    unittest.main()

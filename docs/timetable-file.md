# Timetable file

`timetable.json` holds the scheduled departures from one stop in one direction, for up to a
year. The watch works out the next departures from it on its own, with no phone and no
network. It is written by [`tools/make_timetable.py`](../tools/make_timetable.py) from the
operator's GTFS feed, the format most networks publish their timetables in (in France, on
[transport.data.gouv.fr](https://transport.data.gouv.fr)).

## Make one

The tool runs on any computer with Python 3.9 or later and needs no other package. On
Windows, if it reports an unknown time zone, run `pip install tzdata` once.

1. Download the network's GTFS feed (a `.zip` file).
2. Find the operator's spelling of your stops. Any part of the name works, without accents:

   ```bash
   python3 tools/make_timetable.py GTFS.zip --find-stop justice
   ```

3. Write the timetable. `--from` is where you board, `--to` any later stop of your trip, which
   sets the direction:

   ```bash
   python3 tools/make_timetable.py GTFS.zip --line C3 --from "P. de Justice" --to "Amiral Mouchez" --out timetable.json
   ```

   Repeat `--line` to include a variant or another line serving the same stops, main line
   first (`--line C3 --line C3b`). `--days` sets how many days it covers (60 by default, up
   to the end of the feed). `--line-color 3FA435` sets the badge colour when the feed has none;
   the rider's colour in the UNA app still wins. `--direction Home` replaces the direction
   shown, which is the `--to` stop by default.

4. For the way back, add `--return-out timetable-return.json`. It writes a second file that
   boards at the `--to` stop towards the `--from` stop, with the same lines and days. Check
   with `--find-stop` that the stop on the other side of the road has the same name; if not,
   run the tool a second time with the names swapped.

Trips that a feed gives as a frequency (`frequencies.txt`) are included when their times are
fixed (`exact_times` 1). Those with only an approximate interval ("about every 10 minutes") are
left out with a warning, since the watch would show them as exact. The tool
also leaves out, each with a warning that counts them: trips that can only be boarded or left
on request (`pickup_type` or `drop_off_type` 2 or 3: the rider must call the operator or ask
the driver), trips with no time at the boarding stop, and departures more than 48 hours after
the start of their service day, the latest the watch reads. A trip that passes the boarding
stop twice gives two departures.

When the next departure is 90 minutes away or more, the glance gives a clock time instead of
minutes: `Leave at 05:54`, with the departure after it as `06:24` (`Leave in 7h53` and `8h53` from a departures file, which carries no local time). When it is a day away or
more (a Sunday without service, a timetable that starts later), the glance looks up to a week
of days ahead and reads `Next Mon 06:12`, or `Next 31 Dec 06:12` from six days on, without the departure after it. A
timetable that has not started does not ask to be renewed.

`--from` and `--to` take a stop id, a full stop name, or part of a name when it points at one
name only; stops that share a name (the two sides of a road) are taken together. Every `--line`
must exist in the feed; a line is named by its short name, else its long name, else its
route id. The tool warns when a line code is longer than the 7 bytes the watch shows, or a stop
or direction longer than 31 bytes, and refuses two lines that the watch could not tell apart.
A value it cannot read (a time, a date, a colour) is reported with its table and line. A feed
with no time zone needs `--timezone`.

The period stops on the last day the feed has for the chosen lines (and at `feed_end_date`
when the feed has a `feed_info.txt`), so the watch asks for a new timetable at the right time
instead of showing days without departures. When the service day before the first day has
departures after midnight, the file starts one day earlier, with those departures only. With
`--return-out`, both files are written or neither.

A day with more than 400
departures is refused rather than cut short.

The tool prints the days covered, the number of departures a day and the file size. The watch
reads up to 16 KiB; a typical city line takes 2 to 3 KiB for 60 days.

## Put it on the watch

Connect the watch by USB: it mounts as a drive (`UNA WATCH`) on Windows, macOS and Linux.
Copy `timetable.json`, and `timetable-return.json` if you made one, into the app's folder, `Apps/<folder>/`, next to the `Transit_*.uapp`
file. An app installed from the UNA store is in `Apps/<its app ID>/`. Leave the other files in
the folder alone, eject the drive, then unplug. The glance reads the timetable each time it
opens; no restart is needed for a new timetable.

Make a new timetable before it runs out. From three days before, the title alternates between
the direction and `Update in 3d` (`Update today` on the last day), so the direction stays
readable; after the last day the glance shows `Timetable expired`.

## Way out and way back

With both files on the watch, the glance follows `timetable.json` from midnight and
`timetable-return.json` from 12:00, local time. The rider sets that time, or swaps the two,
in the UNA app ([settings](settings.md)). The direction on the glance says which way it is
showing. With only one of the files, the glance shows it all day.

A file that is on the watch but cannot be used (cut short by an interrupted copy, larger than
16 KiB, or not a timetable) shows `Timetable error`, not `No data yet`. When it is the file
for the current time of day, the glance does not fall back on the other direction: it would
tell the rider to leave for the opposite trip. Copy the file again; the glance picks up the
new copy within half a minute.

The glance has no buttons, so the direction cannot be switched on the watch itself: the
watch's system gives a glance no button presses. A rider who goes home earlier one day sees
the way out until the switch time, unless they change it in the UNA app.

## Which data the glance uses

1. Departures from `departures.json` ([departures file](departures-file.md)) while they are
   fresh, for real-time data. A file dated more than the "Old data after" time ahead of the
   watch's clock is not fresh.
2. Otherwise the timetable. Its departures are scheduled times and never go stale.
3. Otherwise old data from `departures.json`, marked old.

The rider's walking time and margin from the UNA app ([settings](settings.md)) always apply to
the timetable; without them, the defaults are 5 and 1 minutes.

## Format

```json
{
  "schema": 1,
  "generatedAt": 1797843106,
  "line": "C3",
  "mode": "bus",
  "lineColor": "3FA435",
  "stop": "P. de Justice",
  "direction": "Amiral Mouchez",
  "lines": ["C3", "C3b"],
  "lineColors": ["3FA435", ""],
  "firstDay": 20261221,
  "days": "aaaabcbaaaab.",
  "utcOffsets": [[1797721200, 3600], [1806195600, 7200]],
  "patterns": [
    { "t": [18297, 20877, 90000], "l": [0, 0, 1] },
    { "t": [25557, 27146] },
    { "t": [36000] }
  ]
}
```

| Field | Required | Meaning |
|---|---|---|
| `schema` | yes | Always `1`. |
| `generatedAt` | no | When the tool ran, in Unix seconds. For information. |
| `line`, `mode`, `lineColor`, `lineTextColor`, `stop`, `direction` | `line` | As in the [departures file](departures-file.md). |
| `lines` | no | Line codes when there are several: index 0 is `line`, the others are variants or other lines. Up to 8. |
| `lineColors` | no | Badge colour of each entry of `lines`, six hex digits, or `""` for none. |
| `firstDay` | yes | First service day, as the number YYYYMMDD. |
| `days` | yes | One character per service day from `firstDay`: `a` to `z` then `A` to `Z` pick a pattern, `.` means no service. Holidays and school holidays are already resolved by the tool. |
| `utcOffsets` | yes | Pairs `[unix, offset]`: from that instant on, local time is UTC plus `offset` seconds. Covers every clock change in the period, so the watch needs no time-zone database. |
| `patterns` | yes | The departures of one kind of day. `t`: times in seconds after the start of the service day (noon minus 12 hours, see below), sorted. They may pass 24:00 (`90000` is 01:00 the next morning), as in GTFS. `l`: index in `lines` of each departure; absent when all are on `line`. Up to 400 a day; the tool refuses more. |

Times count from "noon minus 12 hours" of the service day, as GTFS defines them: that is
midnight, except on the two days a year the clock changes, when it is an hour before or
after. The watch works out that instant from `utcOffsets`, so departures on clock-change
days are right, before and after the change. It looks at yesterday's, today's and tomorrow's service days, so
night services after midnight and the first departures of the next morning are found.

# Departures file (schema 1)

The watch glance reads its departures from one small JSON file. Whatever produces it (the
watch's own timetable lookup, a relay in the UNA app, or a tool during development) writes
exactly this format, so the glance has a single parser. The watch
code that reads it is `watch/Software/Libs/Source/Departures.cpp`; its tests in
`watch/Tests/` are the reference for edge cases.

Strings may use JSON escapes (`\"`, `\\`, `\/`, `\u00f4`, surrogate pairs); the watch decodes
them before cutting a name to its size. The glance fonts are ASCII only: accented Latin letters
are shown without their accent, composed or decomposed, and a few signs are replaced (`°` by
`o`, `·` by `.`). Names in another script (Greek, Cyrillic, Arabic, CJK) cannot be shown and
appear as question marks.

## Location

| Seen from | Path |
|---|---|
| BLE File Transfer Service | `/Apps/<AppDir>/departures.json` |
| Inside the watch app | `departures.json` |
| Watch simulator | `<fs-root>/departures.json` |

`<AppDir>` is the app's directory, created when the UNA app installs the `.uapp`.

### Writing without a torn read

A `WRITE` at offset 0 truncates the file first, and the watch may read it while the
transfer is still running. Write `departures.tmp`, check it with `DIGEST` when the watch
reports protocol version 5 or later, then `MOVE` it over `departures.json`. If the
watch reads a partial file anyway, it fails to parse it and keeps showing the last good
board.

## Content

```json
{
  "schema": 1,
  "generatedAt": 1766300000,
  "line": "C3",
  "mode": "bus",
  "lineColor": "3FA435",
  "stop": "Palais de Justice",
  "direction": "Amiral Mouchez",
  "walkSec": 300,
  "bufferSec": 60,
  "departures": [
    { "at": 1766300420, "live": true },
    { "at": 1766300900, "live": false, "line": "C3b" }
  ]
}
```

| Field | Type | Required | Meaning |
|---|---|---|---|
| `schema` | int | yes | Always `1`. The watch rejects any other value. |
| `generatedAt` | int | yes | When the data was obtained from its source, in Unix seconds (UTC). The watch measures data age from this value, not from when the file arrived. |
| `line` | string | yes | Line short name, as supplied by the operator (`C3`). Up to 7 bytes. |
| `mode` | string | no | Vehicle, for the icon: `bus`, `tram`, `metro`, `train` or `ferry`, lower case. Any other value shows the bus. Default `bus`. |
| `lineColor` | string | no | Badge colour as six hex digits, like GTFS `route_color` (`3FA435`); a leading `#` is accepted. Default teal. |
| `lineTextColor` | string | no | Colour of the line code on the badge, same format, like GTFS `route_text_color`. Default black or white, whichever reads better on `lineColor`. |
| `stop` | string | no | Boarding stop name, as supplied by the operator. Up to 31 bytes. |
| `direction` | string | no | Headsign or direction, as supplied by the operator. Up to 31 bytes. |
| `walkSec` | int | no | Walking time to the stop, 0 to 7200. Default 0. A value that is not an integer in this range makes the watch reject the file. Replaced by the rider's walking time when they set one in the UNA app ([settings](settings.md)). |
| `bufferSec` | int | no | Personal margin, 0 to 3600. Default 0. Checked like `walkSec`. Replaced by the rider's safety margin when they set one in the UNA app. |
| `departures` | array | yes | Upcoming departures, in any order. An empty array means no service. The watch keeps the four earliest that are later than `generatedAt`. |
| `departures[].at` | int | yes | Departure time at the stop, in Unix seconds (UTC). |
| `departures[].live` | bool | no | `true` for a real-time prediction, `false` for a scheduled time. Default `false`. |
| `departures[].line` | string | no | Line of this departure when it differs from `line`: a variant (`C3b`) or another line serving the same stop and direction. Up to 7 bytes. Default `line`. |
| `departures[].lineColor` | string | no | Badge colour for that line, same format as `lineColor`. Default `lineColor` when the departure is on `line`, else teal. |

Strings longer than the limit are cut at a UTF-8 character boundary. The glance fonts
have ASCII glyphs only, so the watch shows accented letters without their accents
(`Hôtel de Ville` reads `Hotel de Ville`); keep the operator's spelling in the file. Keep the whole
file under 1 KiB, which is room for a few dozen departures.

The watch panel has 64 colours (two bits per channel), so `lineColor` is shown as the nearest
of them: `3FA435` becomes `40C040`. A malformed colour is ignored and the default is used.

`mode` follows GTFS `route_type`: 0 tram, 1 metro, 2 train, 3 bus, 4 ferry. Cable cars,
funiculars and other types show the bus until they get their own icon.

All times are absolute UTC, so the watch can keep counting down while the phone is out of
reach. The watch's clock is set by the phone when they connect.

## How the watch uses it

Let `leaveAt = at - walkSec - bufferSec` for each departure.

| State | Condition | Glance |
|---|---|---|
| No data | No file, or it does not parse | `No data yet` |
| Stale | Data older than 2 minutes, or the rider's "Old data after" setting, or dated further ahead of the watch's clock than that | Next departure, marked old, with no instruction to leave |
| No service | No departure after now | `No departures` |
| Too late | Every upcoming departure has `leaveAt` in the past | Time to the next departure |
| Leave now | First reachable departure has `leaveAt` within a minute | `Leave now` |
| Wait | Otherwise | `Leave in N min` |

When the rider might miss the advised departure, the glance also shows the one after it, at
the right of the instruction and after a thin separator: `Leave in 3 min | 15 min`. The second
number means the same as the first: when to leave for that departure, or, in the "Too late"
state, when it departs. If that departure is on another line or a variant, its code is shown
on a small badge (`Leave in 3 min | [C3b] 18`). The instruction gets a smaller font to make
room; when even that does not fit, only the instruction is shown. The badge in the title row
shows the line of the advised departure.

The two-minute stale threshold is the pilot's initial target and will be revisited
once the network's update frequency has been measured.

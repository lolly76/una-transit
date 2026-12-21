# Store listing

Text and images for the app's page on <https://apps.unawatch.com>. The store account holder
copies them in; nothing here is uploaded automatically.

## Name

UNA Transit

## Short description

When to leave for your bus, tram or train, with your walk to the stop counted in. Offline.

## Description

UNA Transit is a glance that tells you when to leave for your next bus, tram, metro, train
or ferry. It counts your walk to the stop and a safety margin, so the number on your wrist
is the time you have before you head out, not the time the bus comes.

- **Leave in 4 min, or Leave now.** The advice turns green when it is time to go.
- **The departure after it, at a glance.** If you might miss the advised bus, the next one
  sits beside it, with its own line badge when it is a variant or another line.
- **There and back.** Set one timetable for the way out and one for the way back, and the
  glance changes direction at the time you choose, 12:00 by default.
- **Works offline.** The timetable lives on the watch: no phone needed on the way, and no
  data sent anywhere.
- **Looks like your network.** A vehicle icon, the line on a badge in its colour, and the
  direction.
- **Honest about time.** Scheduled times are never shown as live, old data is flagged, and
  the glance warns you before the timetable runs out.

Settings in the UNA app: walking time, safety margin, line colour, when old data counts as
old, whether to show the next departure, the time the glance turns to the way back, and
whether to swap the two directions.

**Setup.** Make a timetable for your line on a computer from your operator's open GTFS
timetables with the free tool in the project, then copy it to the watch over USB. Step by
step guide: https://github.com/lolly76/una-transit/blob/main/docs/timetable-file.md

UNA Transit is open source (MIT): https://github.com/lolly76/una-transit

**Data.** The app contains no timetable data. It was checked against timetables published by
LiA (Le Havre Seine Métropole) on transport.data.gouv.fr under the Open Database Licence
(ODbL). Riders make their own timetable from their operator's open data; see
https://github.com/lolly76/una-transit/blob/main/docs/data-licences.md

## Preview images

Upload these from `store/screenshots/` on the **Details** tab, in this order, then `demo.gif`,
which shows them in turn. They are made from the simulator with a made-up line by
`tools/make_store_images.py`. They are square, because the store crops its previews to a
square: each PNG is 1024 x 1024 and under 30 KB, and the GIF 768 x 768 and under 200 KB.

| File | Caption on the image |
|---|---|
| `1-leave.png` | When to leave, counting your walk to the stop |
| `2-variant.png` | The departure after it, with its own line |
| `3-legs-back.png` | Your way home after the time you set |
| `4-toolate.png` | Too late on foot: when the next buses depart |
| `5-timetable-later.png` | No more service today: the next one is shown |
| `6-stale.png` | Old data is flagged, never shown as fresh |

## Version notes for 0.1.0

First release. Scheduled departures from an offline timetable, the departure after the
advised one, outbound and return timetables switched by time of day, and seven settings in
the UNA app. Tested in the UNA simulator; not yet tried on a physical watch.

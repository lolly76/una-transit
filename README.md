# UNA Transit

**Version 0.1.0 goes to the UNA app store as a first release, tested in the UNA simulator. It has not been tried on a physical watch yet.** See the [audit results and remaining checks](ROADMAP.md#validation-status).

UNA Transit shows when to leave for a favorite line, allowing for walking time and a personal buffer. The glance calculates scheduled departures offline from operator timetables and switches between outbound and return journeys by time of day.

The app is distributed through the UNA app store. Installation and settings through the official Android and iOS apps still need testing on hardware. Live predictions depend on a future data relay in the UNA app.

## Screenshots

![The glance in turn: when to leave, the departure after it, the way home, too late on foot, no more service today, old data](store/screenshots/demo.gif)

| | |
|---|---|
| ![Leave now for line 12; for the departure after it, leave in 13 minutes](store/screenshots/1-leave.png) | ![Leave in 3 minutes, and variant 12b in 18](store/screenshots/2-variant.png) |
| ![Tram T1 towards Gare on the way home](store/screenshots/3-legs-back.png) | ![Too late on foot: the next bus departs in 1 minute, the one after in 4](store/screenshots/4-toolate.png) |
| ![No more service today: next Thursday at 00:15](store/screenshots/5-timetable-later.png) | ![Old data: 6 minutes, marked with a question mark](store/screenshots/6-stale.png) |

The screenshots come from the UNA simulator with made-up lines; [`tools/make_store_images.py`](tools/make_store_images.py) makes them.

## Repository

| Path | Contents |
|---|---|
| [`docs/timetable-file.md`](docs/timetable-file.md) | Making a timetable for your line and copying it to the watch |
| [`docs/departures-file.md`](docs/departures-file.md) | Departures file the watch glance reads |
| [`docs/settings.md`](docs/settings.md) | Rider settings in the UNA app |
| [`watch/`](watch/README.md) | UNA watch glance, its unit tests and simulator |
| [`tools/make_timetable.py`](tools/make_timetable.py) | Writes a timetable from a GTFS feed; tests in `tools/tests` (`python3 -m unittest discover tools/tests`) |
| [`tools/make_departures.py`](tools/make_departures.py) | Writes sample departures files |
| [`docs/release.md`](docs/release.md) | Publishing the watch app on the UNA store |
| [`store/`](store/listing.md) | Store listing, preview images and the competition entry |
| [`docs/data-licences.md`](docs/data-licences.md) | Operators' timetable licences and how to credit them |
| [`docs/una-requests.md`](docs/una-requests.md) | What the project asks UNA for: a Select button in glances, files from the phone |

See the [project roadmap](ROADMAP.md) for milestones, pilot criteria, and technical references.

Use English for project documentation, issue and pull request titles and descriptions, and new commit messages. Keep official transit line and stop names as supplied by the operator.

## Licence

UNA Transit is released under the [MIT licence](LICENSE). The UNA SDK it is built with, and the operators' timetable data, have their own terms: see [docs/data-licences.md](docs/data-licences.md).

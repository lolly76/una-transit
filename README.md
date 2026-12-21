# UNA Transit

**Ready for controlled testing on a physical UNA Watch. Public release is on hold.** See the [audit results and remaining checks](ROADMAP.md#validation-status).

UNA Transit shows when to leave for a favorite line, allowing for walking time and a personal buffer. The glance calculates scheduled departures offline from operator timetables and switches between outbound and return journeys by time of day.

The planned distribution channel is the UNA app store. Installation and settings through the official Android and iOS apps still need testing on hardware. Live predictions depend on a future data relay in the UNA app.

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

See the [project roadmap](ROADMAP.md) for milestones, pilot criteria, and technical references.

Use English for project documentation, issue and pull request titles and descriptions, and new commit messages. Keep official transit line and stop names as supplied by the operator.

## Licence

UNA Transit is released under the [MIT licence](LICENSE). The UNA SDK it is built with, and the operators' timetable data, have their own terms.

# UNA Transit

UNA Transit is a UNA Watch app that shows when to leave for a transit line of the rider's choice, taking walking time and a personal buffer into account. It is distributed through the UNA app store only, so it works the same with Android, iOS or no phone: the official UNA app installs it and edits its settings.

The watch glance and its departure logic are built and tested in the simulator. Next come the rider's settings in the UNA app and scheduled timetables from operators' open data. Real-time departures depend on a data relay in the UNA app, which is not available yet.

## Repository

| Path | Contents |
|---|---|
| [`docs/departures-file.md`](docs/departures-file.md) | Departures file the watch glance reads |
| [`watch/`](watch/README.md) | UNA watch glance, its unit tests and simulator |
| [`tools/make_departures.py`](tools/make_departures.py) | Writes sample departures files |
| [`docs/release.md`](docs/release.md) | Publishing the watch app on the UNA store |

See the [project roadmap](ROADMAP.md) for milestones, pilot criteria, and technical references.

Use English for project documentation, issue and pull request titles and descriptions, and new commit messages. Keep official transit line and stop names as supplied by the operator.

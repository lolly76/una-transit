# UNA Transit

UNA Transit is a planned UNA Watch app that shows when to leave for a favorite transit line, taking walking time and a personal buffer into account. The Android and iOS companions will also let riders choose a trip home or to work from their current location.

The project is at the planning stage. The first milestone is to send two departures from each mobile platform to the watch and measure how fresh they are after the phone has been locked for several hours.

## Repository

| Path | Contents |
|---|---|
| [`docs/departures-file.md`](docs/departures-file.md) | File the companions send to the watch |
| [`watch/`](watch/README.md) | UNA watch glance, its unit tests and simulator |
| [`tools/make_departures.py`](tools/make_departures.py) | Writes sample departures files |
| [`docs/release.md`](docs/release.md) | Publishing the watch app on the UNA store |

Android and iOS companions are not started yet.

See the [project roadmap](ROADMAP.md) for milestones, pilot criteria, and technical references.

Use English for project documentation, issue and pull request titles and descriptions, and new commit messages. Keep official transit line and stop names as supplied by the operator.

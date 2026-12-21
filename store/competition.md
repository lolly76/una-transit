# UNA app competition, December 2026 round

Notes for entering UNA Transit in the [UNA app competition](https://unawatch.com/competition).
Entries close on **31 December 2026**; winners are announced on 8 January.

## Before the form

1. **Make the repository public**, so the screenshot link below works for the judges.
2. **Build the release package** for 0.1.0, following [docs/release.md](../docs/release.md):
   tag the commit `apps-v0.1.0` and run `tools/package_store_release.sh`.
3. **Publish it on the community store**, from <https://apps.unawatch.com>: copy the texts of
   [listing.md](listing.md), add the six images of `store/screenshots/`, upload the zip, then
   **Release** and **Confirm and Publish**. The rules count only apps published there, and
   not apps that were on the store before this round.
4. **Fill in the [entry form](https://forms.gle/yEhqNM2FGw7aBvrW9).**

A physical watch is not required: the rules accept an app shown in the simulator. The store
page says the app has not been tried on a watch yet.

## Answers for the form

The personal fields (email, name, country, developer account email, the watch draw, age,
news by email) are for the entrant to fill in.

**App Name**

UNA Transit

**Unique App ID (generated for the store)**

6D103B399525D86E

**Link to your GitHub, X or Instagram**

https://github.com/lolly76/una-transit

**What does your app do and who is it for?**

UNA Transit is a glance for anyone who takes the bus, tram, metro, train or ferry to work or
school. It tells you when to leave, not just when the bus comes: it subtracts your walk to
the stop and a safety margin, shows "Leave in 4 min" or "Leave now", and the departure after
it in case you miss the first. One timetable for the way out and one for the way back, and
the glance changes direction at the time you choose. Everything is worked out on the watch
from an offline timetable that you make from your operator's open GTFS data with a free
tool, so it works for any network that publishes GTFS and needs no phone on the way.

**What makes your app unique?**

- It answers the question you actually have on the way out, "when do I have to leave?",
  with your walking time built in.
- It works offline on the watch for any city with open GTFS timetables: no server, no
  account, no data leaves the watch.
- It looks like your network: a vehicle icon, the line on a badge in the line's colour, and
  the direction, with variants and other lines shown on their own badge.
- It is honest about time: scheduled times are never shown as live, old data is flagged, and
  it warns before the timetable runs out.
- It was checked against two real networks departure by departure: over 17,000 departures
  over 60 days, and across the March clock change, all matched the published timetables.
- Open source (MIT), with unit tests, simulator tests and documentation.

**What sensors does your app use (if any)**

None

**Link to screenshots or demo video**

https://github.com/lolly76/una-transit#screenshots

**Do you currently own a UNA Watch?**

To be answered by the entrant.

**How did you hear about the competition?**

To be answered by the entrant.

# UNA Transit roadmap

**Goal.** Look at your watch and see which service to catch, where to board, and when to leave. Riders can check a favorite line or plan a trip home or to work from their current location. Every rider chooses their own network, line, stop and direction: nothing in the app is tied to one line or city. The first pilot runs on a commute in Le Havre (line C3); it is a test case, not a design constraint.

**Independent of the phone's operating system.** UNA Transit is a watch app intended for distribution through the UNA app store only. It ships no Android or iOS app of its own: the official UNA app, available on both, installs it and edits its settings. Riders on Android, iOS or with no phone at all get the same app.

**What this means for data.** The watch has no internet access, and the UNA app does not yet pass data from the internet to third-party watch apps. So the app is built in two layers:

- **Scheduled times, on the watch.** The watch computes departures from a timetable file built from the operator's open data (GTFS). Once loaded, the timetable works offline. Feed compatibility varies by network.
- **Real time, through the UNA app.** Live predictions need the UNA app to fetch data and drop it in the watch app's folder. This is a request to UNA (milestone 5). Live snapshots use [departures.json](docs/departures-file.md). Offline schedules use [timetable files](docs/timetable-file.md).

## Validation status

**21 December 2026 — Ready for controlled hardware testing. Public release is on hold.**

The local audit covered [75e0b13](https://github.com/lolly76/una-transit/commit/75e0b13a0d444e7a9dc46cb9291a4e56bbad3a8a). The subsequent [5026432](https://github.com/lolly76/una-transit/commit/5026432e9b474a3f606a47a611da3b41e7723087) changed only the README and licence.

| Local check | Result |
|---|---|
| Automated checks | 62 C++ tests, 15 Python tests and 23 simulator checks passed. The simulator count includes fixture setup. |
| Display and data handling | Reviewed 28 screenshots. The simulator retained valid data during an incomplete transfer and reverted to the timetable once the sample predictions became stale. |
| Timetable comparison | All 17,420 scheduled departures matched an independent reading of the feeds over 60 days starting 21 December 2026. Both directions were checked on LiA C3 (8,060) and Twisto T1 (9,360). Twisto required extraction first ([#39](https://github.com/lolly76/una-transit/issues/39)). |
| Build and packaging | UNA SDK `1a27ae8`, Arm GNU 14.3.Rel1. Validated the manifest and seven settings. A local test tag produced a 44,912-byte `.uapp`. The ZIP passed integrity checks and all three entries matched their source files. The build used the development app ID. |

### Before public release

- [ ] Resolve and retest wrong-direction advice after a corrupt return file [#50](https://github.com/lolly76/una-transit/issues/50), the hidden direction during renewal warnings [#51](https://github.com/lolly76/una-transit/issues/51), and the loss of walking time on malformed input [#52](https://github.com/lolly76/una-transit/issues/52). Review the other open defects before approving a release.
- [ ] Install the build on a physical UNA Watch. Check the display, USB and BLE file transfers, reconnection, battery use and stability over several days. Investigate SDK and linker warnings during hardware validation.
- [ ] Verify installation and settings through the official UNA app on both Android and iOS.
- [ ] Run the ten-trip pilot in milestone 4 and record the results. The target is a correct direction and scheduled time on at least nine trips.
- [ ] Complete the [store release checks](docs/release.md) with the store-issued app ID and test the exact candidate package.

## 1. Watch view and departure logic

- Define the departures file and build a watch glance that reads it, counts down locally and says when to leave. *Done: glance, file format, unit tests and simulator.*
- Calculate when to leave by subtracting walking time and the buffer from the departure time. If the first departure is out of reach, suggest the next one. Handle stale data, the last departure and no service. *Done in the watch logic.*
- Show the line as on the network's signage: an icon for the vehicle (bus, tram, metro, train or ferry), then the line code on a rounded badge in the line's colour (GTFS `route_color`, or the rider's own choice), then the direction. *Done: icon and badge colour from the departures file.*
- In case the rider misses the advised departure, show when to leave for the one after it, with its line when it is a variant or another line. *Done.*
- Build the `.uapp` and install it on a physical watch. Check the glance against the simulator screenshots, and that it reads a file copied to its folder.
- Keep lines, stops and networks out of the code. Line and stop names are shown as the operator supplies them, so test long names and accented characters on the watch's fonts.

## 2. Rider settings in the UNA app

- Declare the settings in the app manifest so the UNA app shows them on Android and iOS: walking time, safety margin, the stale-data threshold, a line colour that overrides the network's, and whether to show the next departure. *Done: see [docs/settings.md](docs/settings.md).*
- Read them on the watch with defaults for every field, as the SDK's configuration contract requires. *Done, and checked in the simulator.*
- Add the stop and direction to watch once the timetable exists (milestone 3): the rider picks them from the timetable's stops, so they cannot be declared before it.
- Check the settings screen in the UNA app on both platforms, and that a change applies the next time the glance opens.

## 3. Scheduled departures for any line

- Write a timetable tool that runs on any computer (Python, no phone): it reads an operator's GTFS feed, keeps the rider's stops and directions, and writes a compact timetable file with its service calendar. *Done: [`tools/make_timetable.py`](tools/make_timetable.py), [timetable file](docs/timetable-file.md).*
- Copy the timetable file to the watch over USB; the watch mounts as a drive on Windows, macOS and Linux. Later, the UNA app can deliver it (milestone 5). *Documented; not yet tried on a watch.*
- On the watch, compute the next departures for today's service day, including services after midnight, holidays and no service. Mark every departure as scheduled, never live, and warn when the timetable is about to expire. *Implemented. Clock changes remain under review in [#8](https://github.com/lolly76/una-transit/issues/8).*
- Test both directions of the pilot commute (C3 between P. de Justice and Amiral Mouchez, in Le Havre) and at least one line of another mode, such as a tram. *Done in the simulator with the LiA feed of 20 December 2026 (C3 both ways, tram A): the watch's departures match the feed's. Still to check on a watch, on the way home.*
- Let the rider pick the stop and direction in the UNA app, from the stops of the timetable on the watch. The UNA app cannot read the timetable today, so for now they are chosen when the timetable is made.

## 4. Home or work direction without a phone

- Done: the glance follows `timetable.json` in the morning and `timetable-return.json` from a time the rider sets in the UNA app (12:00 by default), or the other way round. `make_timetable.py --return-out` writes the way back. See [docs/timetable-file.md](docs/timetable-file.md).
- Switching the direction on the watch itself is not possible yet: a glance receives no button presses (SDK service lifecycle). Ask UNA whether a glance could get one, for example a long press, or check whether a small companion watch app (a utility) could write the choice for the glance to read.
- Evaluate an optional GPS fix on the watch to tell home from work, and measure its battery cost before keeping it.
- Pilot ten trips, five in each direction. Record the direction shown, whether it was right, and how often the rider had to switch it.
- The personal-use version is ready when nine of ten trips show the right direction and a correct scheduled time.

## 5. Real time through the UNA app

- Ask UNA for a data relay in its app: a watch app declares a source in its manifest, and the UNA app fetches it and writes the result to the app's folder when it syncs. The forum thread [letting watch apps share data and receive files](https://dev.unawatch.com/t/feature-ideas-letting-watch-apps-share-data-and-receive-files/119) and UNA's own roadmap item "Weather (App & Glance)" describe the same need.
- If UNA offers it, request a Transit API key, check its permissions and quotas, and decide whether an intermediary service is needed so that no key ships in the app. Show live predictions, their age, and fall back to the timetable when they are stale.
- Measure the age of the data when the rider opens the glance, with the phone locked for several hours, on Android and iOS. Initial target: data less than two minutes old on nine of ten trips; revisit it once the network's update frequency is known. Always flag stale data.
- If no relay is available, decide whether real time is worth a companion app of our own. Only a phone app can do it without UNA, and it must coexist with the UNA app: only one app can transfer files to the watch at a time.

## 6. Plan a trip home or to work from anywhere

- Depends on real time (milestone 5) and on a trip-planning source; verify that the Transit API key grants access to trip planning.
- Show the initial walk, where to board, the next transfer if needed, and the estimated arrival time. Test a direct trip, a trip with a transfer, and a destination with no available service.

## 7. Prepare for distribution

- Ask another rider in a second city to set up their line from their operator's GTFS without changing the code.
- Measure battery use with the glance open and with the timetable lookups. Review the operators' open-data licences and display terms, and the Transit API terms if real time is added.
- Distribute the watch app through the UNA app store (see [docs/release.md](docs/release.md)). Consider listing the open-source code under the SDK's Community Apps.
- Release a beta when setup is repeatable without help, the timetable tool works on Windows, macOS and Linux, and the difference between scheduled and live times is clear to riders.

## Dependencies and references

- The LiA network (Le Havre) publishes its GTFS timetables and GTFS-RT real-time feeds (trip updates, vehicle positions, alerts) as open data on [transport.data.gouv.fr](https://transport.data.gouv.fr/datasets/reseau-urbain-lia). The real-time feeds are a candidate source for milestone 5 and for service alerts.

The UNA app installs watch apps and edits their settings on Android and iOS. Operators publish scheduled timetables as GTFS open data. Real time depends on a relay in the UNA app (not available yet) and on Transit's coverage, permissions and quotas.

- [UNA SDK and simulator](https://github.com/UNAWatch/una-sdk)
- [UNA app configuration fields](https://www.developers.unawatch.com/latest/app-config-fields.html)
- [UNA Bluetooth file transfer service](https://www.developers.unawatch.com/latest/BLE-File-Transfer-Service.html)
- [UNA public roadmap](https://roadmap.unawatch.com/) and [developer forum](https://dev.unawatch.com/)
- [GTFS reference](https://gtfs.org/documentation/schedule/reference/)
- [French public transport open data](https://transport.data.gouv.fr/)
- [Transit API access](https://transitapp.com/partners/apis) and [documentation](https://api-doc.transitapp.com/)

# UNA Transit roadmap

**Goal.** Look at your watch and see which service to catch, where to board, and when to leave. Riders can check a favorite line or plan a trip home or to work from their current location. Every rider chooses their own network, line, stop and direction: nothing in the app is tied to one line or city. The first pilot runs on a commute in Le Havre (line C3); it is a test case, not a design constraint.

**Independent of the phone's operating system.** UNA Transit is a watch app intended for distribution through the UNA app store only. It ships no Android or iOS app of its own: the official UNA app, available on both, installs it and edits its settings. Riders on Android, iOS or with no phone at all get the same app.

**What this means for data.** The watch has no internet access, and the UNA app does not yet pass data from the internet to third-party watch apps. So the app is built in two layers:

- **Scheduled times, on the watch.** The watch computes departures from a timetable file built from the operator's open data (GTFS). Once loaded, the timetable works offline. Feed compatibility varies by network.
- **Real time, through the UNA app.** Live predictions need the UNA app to fetch data and drop it in the watch app's folder. This is a request to UNA (milestone 5). Live snapshots use [departures.json](docs/departures-file.md). Offline schedules use [timetable files](docs/timetable-file.md).

## Validation status

**21 December 2026 — Ready for controlled hardware testing. Public release is on hold.**

The local audit covered [75e0b13](https://github.com/lolly76/una-transit/commit/75e0b13a0d444e7a9dc46cb9291a4e56bbad3a8a). The subsequent [5026432](https://github.com/lolly76/una-transit/commit/5026432e9b474a3f606a47a611da3b41e7723087) changed only the README and licence. After the fix plan, the same checks were run again on [6af3667](https://github.com/lolly76/una-transit/commit/6af3667), which includes [#54](https://github.com/lolly76/una-transit/pull/54) and [#55](https://github.com/lolly76/una-transit/pull/55). Both runs used UNA SDK `1a27ae8` and Arm GNU 14.3.Rel1.

| Local check | Audit, 75e0b13 | After the fixes, 6af3667 |
|---|---|---|
| Automated checks | 62 C++ tests, 15 Python tests and 23 simulator checks passed. The simulator count includes fixture setup. | 79 C++ tests, 43 Python tests and 33 simulator checks passed. The simulator checks now assert the text shown, not only that the simulator ran ([#37](https://github.com/lolly76/una-transit/issues/37)). |
| Display and data handling | Reviewed 28 screenshots. The simulator retained valid data during an incomplete transfer and reverted to the timetable once the sample predictions became stale. | Reviewed the 16 scenario screenshots. Long waits read `Leave in 7h53` from a departures file, a later day `Next Thu 00:15`, an unreadable timetable `Timetable error`, and the renewal notice alternates with the direction. All match [docs/timetable-file.md](docs/timetable-file.md). |
| Timetable comparison | All 17,420 scheduled departures matched an independent reading of the feeds over 60 days starting 21 December 2026. Both directions were checked on a LiA bus line (8,060) and Twisto T1 (9,360). Twisto required extraction first ([#39](https://github.com/lolly76/una-transit/issues/39)). | Every departure the watch works out over 60 days from 21 December 2026 matched an independent reading of the feeds, both directions: the same LiA bus line (8,061, one more than before: the night before the first day, [#27](https://github.com/lolly76/una-transit/issues/27)) and Twisto T1 Château Quatrans – Gare SNCF (9,362), 17,423 in all. Twisto's zip, with its tables in a folder, is read as published ([#18](https://github.com/lolly76/una-transit/issues/18)). Across the clock change, Twisto T1 from 21 March to 3 April 2027 matched too (2,104). |
| Build and packaging | A local test tag produced a 44,912-byte `.uapp`. Validated the manifest and seven settings. The ZIP passed integrity checks and all three entries matched their source files. The build used the development app ID. | An untagged build produced a 49,204-byte `.uapp`. Validated the manifest and seven settings. The tagged packaging run was not repeated. |

The comparisons read GTFS times from noon minus 12 hours, as the watch does since [#8](https://github.com/lolly76/una-transit/issues/8). They check the watch against the GTFS definition, not against how an operator meant its times: Twisto T1 has no departure before the change on 28 March, so the rule makes no difference there, and the LiA feed ends on 21 February, before the change. How LiA encodes its night buses on clock-change days is still to be checked on a later feed.

### Before public release

Version 0.1.0 goes to the store before these checks, for the December 2026 [UNA app competition](store/competition.md), which accepts apps shown in the simulator. Its store page says it has not been tried on a watch. The checks below come before the next release.

- [x] Resolve and retest wrong-direction advice after a corrupt return file [#50](https://github.com/lolly76/una-transit/issues/50), the hidden direction during renewal warnings [#51](https://github.com/lolly76/una-transit/issues/51), and the loss of walking time on malformed input [#52](https://github.com/lolly76/una-transit/issues/52). Work through the other open defects in the order of the [fix plan](#fix-plan). *Done in [#54](https://github.com/lolly76/una-transit/pull/54) and [#55](https://github.com/lolly76/una-transit/pull/55), retested on 6af3667 (table above). The battery measurement for [#14](https://github.com/lolly76/una-transit/issues/14) moves to the hardware check below.*
- [ ] Install the build on a physical UNA Watch. Check the display, USB and BLE file transfers, reconnection, battery use and stability over several days. Investigate SDK and linker warnings during hardware validation.
- [ ] Verify installation and settings through the official UNA app on both Android and iOS.
- [ ] Run the ten-trip pilot in milestone 4 and record the results. The target is a correct direction and scheduled time on at least nine trips.
- [ ] Complete the [store release checks](docs/release.md) with the store-issued app ID and test the exact candidate package. *The store issued `6D103B399525D86E` on 21 December 2026; it is in the manifest and both builds.*

### Fix plan

40 defects and improvements were open on 21 December 2026. They are fixed in the batches below, top to bottom, and in the order listed inside a batch. Each issue carries two labels: its batch (`batch 1: wrong instruction`) and its position in the plan (`order 03`).

| Batch | What is at stake | Issues, in order | Gate |
|---|---|---|---|
| 0. Test harness | Make the simulator tests check the text shown, and add the missing scenario, so later fixes can be tested on screen. | [#37](https://github.com/lolly76/una-transit/issues/37), [#31](https://github.com/lolly76/una-transit/issues/31) | First |
| 1. Wrong instruction on the watch | The glance can tell the rider to leave at the wrong time or for the wrong direction. | [#50](https://github.com/lolly76/una-transit/issues/50), [#52](https://github.com/lolly76/una-transit/issues/52), [#51](https://github.com/lolly76/una-transit/issues/51), [#9](https://github.com/lolly76/una-transit/issues/9), [#35](https://github.com/lolly76/una-transit/issues/35), [#8](https://github.com/lolly76/una-transit/issues/8), [#45](https://github.com/lolly76/una-transit/issues/45), [#12](https://github.com/lolly76/una-transit/issues/12) | Blocks hardware pilot |
| 2. Wrong or incomplete timetable | The tool writes a timetable that looks valid but has missing, extra or unusable departures. | [#40](https://github.com/lolly76/una-transit/issues/40), [#41](https://github.com/lolly76/una-transit/issues/41), [#19](https://github.com/lolly76/una-transit/issues/19), [#22](https://github.com/lolly76/una-transit/issues/22), [#17](https://github.com/lolly76/una-transit/issues/17), [#42](https://github.com/lolly76/una-transit/issues/42), [#24](https://github.com/lolly76/una-transit/issues/24), [#27](https://github.com/lolly76/una-transit/issues/27), [#34](https://github.com/lolly76/una-transit/issues/34), [#43](https://github.com/lolly76/una-transit/issues/43) | Blocks hardware pilot |
| 3. Feed and input handling | The tool refuses a usable feed, or fails with a misleading message. | [#18](https://github.com/lolly76/una-transit/issues/18), [#21](https://github.com/lolly76/una-transit/issues/21), [#23](https://github.com/lolly76/una-transit/issues/23), [#20](https://github.com/lolly76/una-transit/issues/20), [#46](https://github.com/lolly76/una-transit/issues/46), [#26](https://github.com/lolly76/una-transit/issues/26), [#13](https://github.com/lolly76/una-transit/issues/13), [#25](https://github.com/lolly76/una-transit/issues/25) | Blocks second-city test (milestone 7) |
| 4. Display | The glance is correct but hard to read or unclear. | [#28](https://github.com/lolly76/una-transit/issues/28), [#44](https://github.com/lolly76/una-transit/issues/44), [#11](https://github.com/lolly76/una-transit/issues/11), [#29](https://github.com/lolly76/una-transit/issues/29), [#30](https://github.com/lolly76/una-transit/issues/30), [#15](https://github.com/lolly76/una-transit/issues/15), [#48](https://github.com/lolly76/una-transit/issues/48), [#47](https://github.com/lolly76/una-transit/issues/47), [#16](https://github.com/lolly76/una-transit/issues/16) | Blocks public release |
| 5. Release tooling and efficiency | Release script, remaining documentation and battery use. | [#33](https://github.com/lolly76/una-transit/issues/33), [#32](https://github.com/lolly76/una-transit/issues/32), [#14](https://github.com/lolly76/una-transit/issues/14) | Blocks public release |

**Status on 21 December 2026:** the issues of the plan are fixed and merged, each with a test. For [#14](https://github.com/lolly76/una-transit/issues/14), the last one, the glance now keeps the departures it worked out until the first has passed or the day, the leg or a file changes (one reading of the timetable in several minutes instead of one every 5 seconds), and parses the departures file only when its bytes changed. What [#14](https://github.com/lolly76/una-transit/issues/14) still asks for is the current draw with the glance open, before and after, measured on a watch (milestone 7).

Decisions taken with the maintainer:

- [#8](https://github.com/lolly76/una-transit/issues/8): timetable times count from noon minus 12 hours, as GTFS defines them, on the watch. How LiA encodes its night buses on clock-change days is still to be checked on the real feed.
- [#35](https://github.com/lolly76/una-transit/issues/35): a live file dated ahead of the watch's clock by more than the "Old data after" setting counts as old.
- [#40](https://github.com/lolly76/una-transit/issues/40): trips boarded or left on request only are left out of the timetable, with a warning that counts them.
- [#42](https://github.com/lolly76/una-transit/issues/42): 48:00:00 is the latest service-day time on both sides; the tool leaves later departures out with a warning.

Chosen while fixing, to be confirmed on a watch: for [#30](https://github.com/lolly76/una-transit/issues/30), [#15](https://github.com/lolly76/una-transit/issues/15) and [#48](https://github.com/lolly76/una-transit/issues/48), a wait of 90 minutes or more reads as a clock time (`Leave at 05:54`), and a departure a day or more away reads `Next Mon 06:12` after a look of up to a week of days ahead.

#### Workflow for one fix

The project uses no GitHub-hosted runners. A Claude Code session on the maintainer's own computer, which has the SDK, the toolchain and the feeds, acts as the runner: it runs every check below and pastes the results into the pull request.

1. **Pick** the next issue of the plan. One issue is one branch and one pull request. Group two issues only when they change the same function, and say so in the pull request.
2. **Reproduce** it with a test that fails: a unit test in `watch/Tests` or `tools/tests`, or a simulator scenario when the defect is what the glance shows. Use the reproduction and the acceptance criteria written in the issue.
3. **Fix** it with the smallest change that makes the test pass. When a file format or a limit changes, change the tool, the watch and the page in `docs/` together.
4. **Check locally**, from the repository root with `UNA_SDK` set:

   ```bash
   python3 -m unittest discover tools/tests
   ```

   ```bash
   cmake -S watch/Tests -B build/watch-tests -DCMAKE_BUILD_TYPE=Debug && cmake --build build/watch-tests && ctest --test-dir build/watch-tests --output-on-failure
   ```

   ```bash
   cmake -S watch/Software/simulator -B build/watch-sim && cmake --build build/watch-sim && ctest --test-dir build/watch-sim --output-on-failure
   ```

   After a change to the settings or the manifest, also run the check in [docs/settings.md](docs/settings.md). After a change to what the glance shows, look at the screenshots in `build/watch-sim/glance-*.bmp`.
5. **Open the pull request** with `Fixes #N`, the test added and the output of the checks. The issue closes when it is merged.
6. **At the end of a batch**, rerun the timetable comparison against the LiA and Twisto feeds, update the table in [Validation status](#validation-status), and tick the gate. Batches 1 and 2 must be closed before the ten-trip pilot; all of them before a public release.

A fix that can only be confirmed on a watch (display, transfers, battery) stays open with the label `help wanted` until it has been checked on hardware.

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
- On the watch, compute the next departures for today's service day, including services after midnight, holidays and no service. Mark every departure as scheduled, never live, and warn when the timetable is about to expire. *Implemented. On clock-change days, times count from noon minus 12 hours, as GTFS defines them; to be checked against the LiA night buses on such a day.*
- Test both directions of a pilot bus line and at least one line of another mode, such as a tram. *Done in the simulator with the LiA feed of 20 December 2026 (a bus line both ways, tram A): the watch's departures match the feed's. Still to check on a watch.*
- Let the rider pick the stop and direction in the UNA app, from the stops of the timetable on the watch. The UNA app cannot read the timetable today, so for now they are chosen when the timetable is made.

## 4. Home or work direction without a phone

- Done: the glance follows `timetable.json` in the morning and `timetable-return.json` from a time the rider sets in the UNA app (12:00 by default), or the other way round. `make_timetable.py --return-out` writes the way back. See [docs/timetable-file.md](docs/timetable-file.md).
- Switching the direction on the watch itself is not possible yet: a glance receives no button presses (SDK service lifecycle). Ask UNA whether a glance could get one, for example a long press, or check whether a small companion watch app (a utility) could write the choice for the glance to read. *Drafted in [docs/una-requests.md](docs/una-requests.md).*
- Evaluate an optional GPS fix on the watch to tell home from work, and measure its battery cost before keeping it.
- Pilot ten trips, five in each direction. Record the direction shown, whether it was right, and how often the rider had to switch it.
- The personal-use version is ready when nine of ten trips show the right direction and a correct scheduled time.

## 5. Real time through the UNA app

- Ask UNA for a data relay in its app: a watch app declares a source in its manifest, and the UNA app fetches it and writes the result to the app's folder when it syncs. The forum thread [letting watch apps share data and receive files](https://dev.unawatch.com/t/feature-ideas-letting-watch-apps-share-data-and-receive-files/119) and UNA's own roadmap item "Weather (App & Glance)" describe the same need. *Our use case is drafted in [docs/una-requests.md](docs/una-requests.md).*
- If UNA offers it, request a Transit API key, check its permissions and quotas, and decide whether an intermediary service is needed so that no key ships in the app. Show live predictions, their age, and fall back to the timetable when they are stale.
- Measure the age of the data when the rider opens the glance, with the phone locked for several hours, on Android and iOS. Initial target: data less than two minutes old on nine of ten trips; revisit it once the network's update frequency is known. Always flag stale data.
- If no relay is available, decide whether real time is worth a companion app of our own. Only a phone app can do it without UNA, and it must coexist with the UNA app: only one app can transfer files to the watch at a time.

## 6. Plan a trip home or to work from anywhere

- Depends on real time (milestone 5) and on a trip-planning source; verify that the Transit API key grants access to trip planning.
- Show the initial walk, where to board, the next transfer if needed, and the estimated arrival time. Test a direct trip, a trip with a transfer, and a destination with no available service.

## 7. Prepare for distribution

- Ask another rider in a second city to set up their line from their operator's GTFS without changing the code.
- Measure battery use with the glance open and with the timetable lookups. Review the operators' open-data licences and display terms, and the Transit API terms if real time is added. *Licences of the LiA and Twisto feeds reviewed on 21 December 2026: [docs/data-licences.md](docs/data-licences.md).*
- Distribute the watch app through the UNA app store (see [docs/release.md](docs/release.md)). Consider listing the open-source code under the SDK's Community Apps. *Store texts and preview images: [store/listing.md](store/listing.md).*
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

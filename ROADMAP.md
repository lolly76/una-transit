# UNA Transit roadmap

**Goal.** Look at your watch and see which service to catch, where to board, and when to leave. Riders can check a favorite line or plan a trip home or to work from their current location. Every rider chooses their own network, line, stop and direction: nothing in the app is tied to one line or city. The first pilot runs on a commute in Le Havre (line C3); it is a test case, not a design constraint. The app should work on any network covered by the Transit API.

**Android and iOS.** From the first prototype, both companion apps must offer the same features and send departures to a single UNA watch app using the same timestamped file format. Validate each milestone separately on each platform.

## 1. Verify the phone-to-watch connection

- Request a Transit API key and check its permissions and quotas. In parallel, build a UNA watch view that reads a small timestamped file.
- From each mobile prototype, send two sample departures over Bluetooth. Then send a real departure for the line, stop and direction the rider selected.
- With a physical watch, test each phone alongside the official UNA app. Check reconnection after a Bluetooth interruption. Then lock the phone for several hours with the companion in the background and the rider still in the same location. In this scenario, entering a new zone cannot trigger a refresh.
- Measure the age of the data when the rider opens the watch view. If fresh data requires opening the companion, use manual sync for diagnosis and resolve the refresh trigger before expanding the feature set.
- Repeat the Android test in battery saver mode. On both platforms, revoke Bluetooth permission, check that the companion explains the problem, then restore permission and verify that transfers resume.
- Use the simulator while a watch is unavailable. Keep Bluetooth validation pending until the tests pass on hardware.

## 2. Show departures for a favorite line

- On either phone, let riders select a network, line, stop, and direction for each leg of the commute. Store favorites in the companion, along with the walking time to each stop and an adjustable time buffer.
- Show the next two departures on the watch. Identify each as a live prediction or a scheduled time, show the age of the data, and update the countdown locally.
- Calculate when to leave by subtracting walking time and the buffer from the departure time. If the first departure is out of reach, suggest the next one. Hide the instruction to leave when cached data is stale. Handle the last bus, no service, and loss of connectivity.
- Keep lines, stops and networks out of the code: they come only from the rider's settings. Line and stop names are shown as the operator supplies them, so test long names and accented characters.
- Test both directions of the pilot commute (C3 between Palais de Justice and Amiral Mouchez, in Le Havre), and at least one other line of a different mode, such as a tram. At a glance, the rider should know whether to leave now, wait, or check an outdated departure time.

## 3. Select the home or work commute automatically

- Set up home and work zones in the companion. At home, suggest the outbound trip. At work, suggest the return trip. Let the rider switch direction on the watch.
- Elsewhere, offer “Go home,” “Go to work,” and the favorite line. Offer manual selection if the location is unavailable or ambiguous. Routing from a new location follows in milestone 4.
- Pilot ten trips per platform, five in each direction. Record the selected direction, prediction age, how often the rider has to open the companion, and API call count.
- Initial target on each platform: on at least nine of ten trips, show the correct direction and data less than two minutes old without opening the companion. Revisit the threshold after measuring the network’s update frequency. Always flag stale data.
- The personal-use version is ready once the pilot passes on both platforms.

## 4. Plan a trip home or to work from anywhere

- Verify that the project’s Transit API key grants access to trip planning.
- Let the rider choose home or work from their current location. Show the initial walk, where to board, the next transfer if needed, and the estimated arrival time.
- Open the full itinerary in Transit on the phone. Test this on Android and iOS and keep the summary on the watch if Transit is not installed.
- Test a direct trip, a trip with a transfer, and a destination with no available service. If the key lacks routing access, offer to open Transit on the phone and keep itinerary display on the watch pending.

## 5. Prepare for distribution

- Ask another rider in a second city to configure a line without changing the code. Include a service that provides scheduled departures only.
- Measure API calls per rider, battery use, and recovery after a Bluetooth interruption. Review quotas, display terms, and API key handling before public distribution.
- Keep preferences on the phone and send only the necessary trip summary to the watch. Decide whether an intermediary service is needed based on Transit’s terms and observed usage.
- Distribute the watch app through the UNA app store (see [docs/release.md](docs/release.md)).
- Release a beta when setup is repeatable on both platforms, offline behavior is clear to riders, and the API access terms and quota support the intended audience.

## Dependencies and references

Transit offers departure data and trip planning. Verify coverage, permissions, and quotas with the project key. UNA documents the Bluetooth file transfer protocol. Data freshness while the companion runs in the background still needs to be measured end to end on each platform.

- [Transit API access and app links](https://transitapp.com/partners/apis)
- [Transit API documentation](https://api-doc.transitapp.com/)
- [UNA Bluetooth file transfer service](https://www.developers.unawatch.com/latest/BLE-File-Transfer-Service.html)
- [UNA SDK and simulator](https://github.com/UNAWatch/una-sdk)
- [Apple background Bluetooth processing](https://developer.apple.com/library/archive/documentation/NetworkingInternetWeb/Conceptual/CoreBluetooth_concepts/CoreBluetoothBackgroundProcessingForIOSApps/PerformingTasksWhileYourAppIsInTheBackground.html)
- [Android background Bluetooth communication](https://developer.android.com/develop/connectivity/bluetooth/ble/background)
- [Android geofencing](https://developer.android.com/develop/sensors-and-location/location/geofencing)

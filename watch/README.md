# UNA Transit watch glance

The glance calculates when to leave using [offline timetables](../docs/timetable-file.md) or a fresh [departure snapshot](../docs/departures-file.md). See the [validation status](../ROADMAP.md#validation-status) for hardware checks and release readiness.

| Path | Contents |
|---|---|
| `Software/Libs/Source/Departures.cpp` | Parsing and leave-time logic, no kernel dependency |
| `Software/Libs/Source/Service.cpp` | Glance service: reads the settings and the timetable when the glance opens, every 5 s reads the departures file again (parsing it only when it changed) and works the timetable's departures out again only once the first has passed or the day or the leg changes, updates the text every tick |
| `Software/App/UnaTransit-CMake/` | `.uapp` build for the watch |
| `Software/simulator/` | Desktop simulator and one test per glance state, checking the text shown and saving a screenshot |
| `Tests/` | Host unit tests (GoogleTest) |
| `samples/departures.json` | Example file |
| `app-manifest.json`, `Resources/` | Store manifest and icons. `mode_*.png` are the glance's vehicle pictograms, drawn by `tools/make_mode_icons.py` and converted to `Software/Libs/Header/ModeIcons.h` with the SDK's `png2abgr2222.py` (see the script) |

## Set up

Clone the [UNA SDK](https://github.com/UNAWatch/una-sdk) and point `UNA_SDK` at it. The project is
tested with commit `1a27ae894da65725bd76e4707b92128f5e230941`. The simulator also needs the SDK's LVGL
submodule and SDL2:

```bash
git clone https://github.com/UNAWatch/una-sdk.git ~/una-sdk
```

```bash
git -C ~/una-sdk submodule update --init --depth 1 ThirdParty/lvgl
```

```bash
export UNA_SDK=~/una-sdk
```

On Debian or Ubuntu, install `libsdl2-dev`.

## Unit tests

From the repository root:

```bash
cmake -S watch/Tests -B build/watch-tests -DCMAKE_BUILD_TYPE=Debug && cmake --build build/watch-tests && ctest --test-dir build/watch-tests --output-on-failure
```

## Simulator

```bash
cmake -S watch/Software/simulator -B build/watch-sim && cmake --build build/watch-sim && ctest --test-dir build/watch-sim --output-on-failure
```

`ctest` writes one screenshot per state to `build/watch-sim/glance-*.bmp`. To try a file by
hand, write it into an empty folder and open the simulator window:

```bash
python3 tools/make_departures.py --scenario leave --out /tmp/una-fs/departures.json && build/watch-sim/bin/UnaTransitSimulator --fs-root /tmp/una-fs
```

Scenarios: `wait`, `leave`, `toolate`, `variant`, `stale`, `none`. A timetable works the same
way: write `timetable.json` with `tools/make_timetable.py` ([timetable file](../docs/timetable-file.md))
into the folder. `tools/tests/mini_gtfs.py` writes a synthetic GTFS feed to try it on. To try the rider settings,
copy `watch/samples/app_config.json` into the same folder and edit it
([docs/settings.md](../docs/settings.md)); the glance reads it when it opens.

## Watch build

Needs the Arm GNU Toolchain 14.3.Rel1 or later on `PATH` (not a Linux distribution's
`gcc-arm-none-eabi`); see the SDK's `Docs/sdk-setup.md`. The `.uapp` lands in `Output/`.

```bash
cmake -G "Unix Makefiles" -S watch/Software/App/UnaTransit-CMake -B build/watch-app && cmake --build build/watch-app
```

It builds, but has not run on a watch yet. To publish it on the UNA store, follow
[docs/release.md](../docs/release.md). `APP_ID` is a development id until the store issues
the real one.

Timetables (`timetable.json`, and `timetable-return.json` for the way back) and departures
files are copied to the app's folder over USB. A departures file can also be pushed to
`/Apps/<AppDir>/departures.json` with any client of the UNA BLE File Transfer Service.

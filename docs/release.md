# Releasing the watch app on the UNA store

**Public release is on hold pending [hardware validation and defect review](../ROADMAP.md#validation-status).**

The planned distribution channel is the UNA app store, <https://apps.unawatch.com>.
The store and the UNA phone app install it on the watch. The release script prepares the
upload; a person signs in to the store, uploads and publishes.

## Before the first release

1. **Store App ID.** The store issued `6D103B399525D86E` (apps.unawatch.com, **Add New**,
   **Generate**). It is set in `watch/app-manifest.json` (`id`),
   `watch/Software/App/UnaTransit-CMake/CMakeLists.txt` and
   `watch/Software/simulator/CMakeLists.txt` (`APP_ID`), and the release script refuses
   a package where they differ. The phone app recognises new versions by this id, so it
   never changes again.
2. **Development builds share it.** A build installed by hand uses the same id and the
   same folder on the watch, `Apps/6D103B399525D86E/`, as the store version.
3. **Check the name.** `APP_USER_NAME` in the app's `CMakeLists.txt` is the name on the
   watch and the start of the `.uapp` file name. `name` in the manifest is the store name.

## Each release

1. Set `appVersion` and `binary` (`Transit_<version>.uapp`) in `watch/app-manifest.json`.
2. Stamp the minimum firmware from the SDK you build with:

   ```bash
   python3 "$UNA_SDK/Utilities/Scripts/app_packer/min_kernel_version.py" --stamp watch/app-manifest.json
   ```

3. Commit, then tag the commit `apps-v<version>`, for example `apps-v0.1.0`. The build takes
   its version from this tag.
4. With `UNA_SDK` set and the Arm GNU Toolchain 14.3.Rel1 or later on `PATH`:

   ```bash
   tools/package_store_release.sh
   ```

   It refuses a dirty tree, a missing tag or mismatched ids, runs the unit and simulator
   tests, builds the `.uapp` from scratch and writes `dist/UnaTransit_<version>.zip`.
5. Install that exact `.uapp` on a watch, copy a `timetable.json` made with
   `tools/make_timetable.py` to it and check the glance.
6. Push the tag.
7. On the store, open the app's page, **Version** tab, **Upload New**, choose the zip, then
   **Release** and **Confirm and Publish**.

Preview images go on the app's **Details** tab (up to 10, PNG or JPEG up to 1 MB). The
simulator screenshots in `build/watch-sim/glance-*.bmp` can be converted to PNG for this.

## What the store does not cover

The store package contains the app, manifest and icon. Riders supply their own [offline timetables](timetable-file.md) for outbound and return journeys. The simulator also accepts [departure snapshots](departures-file.md). Automatic live updates depend on a future relay in the UNA app.

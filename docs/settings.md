# Rider settings

The rider sets these in the UNA phone app, on Android or iOS, when they install UNA Transit
and at any time afterwards. Nothing else is needed on the phone: the fields are declared in
[`watch/app-manifest.json`](../watch/app-manifest.json) (`configFields`), the UNA app shows
them, and it writes the answers to `app_config.json` in the app's folder on the watch. The
contract is the SDK's [App Configuration Fields](https://github.com/UNAWatch/una-sdk/blob/main/Docs/app-config-fields.md).

| Field | Label in the UNA app | Type | Default | Range | Effect on the watch |
|---|---|---|---|---|---|
| `walkMinutes` | Walk to the stop | int | 5 | 0 to 120 min | Replaces the departures file's `walkSec` once the rider has set it. |
| `bufferMinutes` | Safety margin | int | 1 | 0 to 30 min | Replaces `bufferSec` once the rider has set it. |
| `staleMinutes` | Old data after | int | 2 | 1 to 60 min | Data older than this is marked old and gives no instruction to leave. |
| `lineColor` | Line colour | string | empty | six hex digits, optional `#` | Colour of the badge for the board's line. Empty keeps the network's colour; variants with their own colour keep it. |
| `showNext` | Show the next departure | bool | true | | Shows the departure after the advised one. |
| `returnFrom` | Way back from | string | 12:00 | HH:MM, 24-hour clock | Local time from which the glance follows `timetable-return.json` instead of `timetable.json`, until midnight. |
| `swapLegs` | Swap the way out and back | bool | false | | The way back in the morning and the way out from `returnFrom`, for example when working nights. |

A walking time or margin the rider has not touched is absent from the file, so the value in
the departures file still applies. The other fields fall back to the defaults above. A
missing, unreadable or malformed settings file never stops the glance: it uses the defaults.

The watch reads the file each time the glance opens, so a change made in the UNA app applies
the next time the rider opens the glance.

## Changing the fields

The field table in
[`watch/Software/Libs/Source/AppConfigFields.cpp`](../watch/Software/Libs/Source/AppConfigFields.cpp)
must repeat the manifest's ids, defaults and bounds. Check both together:

```bash
python3 "$UNA_SDK/Utilities/Scripts/app_packer/validate_app_config.py" --check watch/app-manifest.json \
    --check-bounds watch/Software/Libs/Source/AppConfigFields.cpp
```

`tools/package_store_release.sh` runs the same check. Never rename a field id: the UNA app
stores the rider's value under it, and a new id loses that value.

## Trying it without a phone

The simulator reads `app_config.json` from its `--fs-root` folder.
[`watch/samples/app_config.json`](../watch/samples/app_config.json) sets a two-minute walk, no
margin, a red badge and no next departure; `ctest` in `build/watch-sim` checks that the glance
loads it. On a watch, the same file can be copied to the app's folder over USB.

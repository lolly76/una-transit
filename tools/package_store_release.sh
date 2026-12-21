#!/usr/bin/env bash
# Build the UNA Transit glance from a clean, tagged commit and write the zip to upload
# to the UNA app store (https://apps.unawatch.com). See docs/release.md.
#
#   tools/package_store_release.sh
#
# Needs UNA_SDK, the Arm GNU toolchain on PATH, and the commit tagged apps-v<appVersion>.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"

: "${UNA_SDK:?Set UNA_SDK to the UNA SDK root}"
manifest="watch/app-manifest.json"
cmake_file="watch/Software/App/UnaTransit-CMake/CMakeLists.txt"

read_manifest() { python3 -c "import json,sys; print(json.load(open('$manifest'))[sys.argv[1]])" "$1"; }
version="$(read_manifest appVersion)"
binary="$(read_manifest binary)"
app_id="$(read_manifest id)"
icon="$(read_manifest icon)"

fail() { echo "error: $*" >&2; exit 1; }

# 1. Manifest, ids and tag agree, and the tree is clean.
cmake_id="$(sed -n 's/^set(APP_ID "\([0-9A-F]*\)")/\1/p' "$cmake_file")"
[ "$cmake_id" = "$app_id" ] || fail "APP_ID $cmake_id in $cmake_file differs from id $app_id in $manifest"
sim_file="watch/Software/simulator/CMakeLists.txt"
sim_id="$(sed -n 's/^ *APP_ID "\([0-9A-F]*\)".*/\1/p' "$sim_file")"
[ "$sim_id" = "$app_id" ] || fail "APP_ID $sim_id in $sim_file differs from id $app_id in $manifest"
[ -z "$(git status --porcelain)" ] || fail "uncommitted changes; commit them first"
tag="apps-v$version"
[ "$(git rev-parse -q --verify "refs/tags/$tag^{commit}" || true)" = "$(git rev-parse HEAD)" ] \
    || fail "HEAD is not tagged $tag"

python3 "$UNA_SDK/Utilities/Scripts/app_packer/min_kernel_version.py" --check "$manifest"
python3 "$UNA_SDK/Utilities/Scripts/app_packer/validate_app_config.py" --check "$manifest" \
    --check-bounds "$root/watch/Software/Libs/Source/AppConfigFields.cpp"

# 2. Unit tests, simulator and timetable tool tests.
cmake -S watch/Tests -B build/watch-tests -DCMAKE_BUILD_TYPE=Debug
cmake --build build/watch-tests -j
ctest --test-dir build/watch-tests --output-on-failure
cmake -S watch/Software/simulator -B build/watch-sim
cmake --build build/watch-sim -j
ctest --test-dir build/watch-sim --output-on-failure
python3 -m unittest discover tools/tests

# 3. Watch build from scratch.
rm -rf build/watch-app "watch/Output/$binary"
cmake -G "Unix Makefiles" -S watch/Software/App/UnaTransit-CMake -B build/watch-app
cmake --build build/watch-app -j 2>&1 | tee build/watch-app.log
[ -f "watch/Output/$binary" ] || fail "build did not produce watch/Output/$binary (see build/watch-app.log)"
grep -q "$app_id" build/watch-app.log || fail "packer log does not mention APP_ID $app_id"

# 4. Zip: .uapp, manifest and icon at the root.
mkdir -p dist
zip_path="$root/dist/UnaTransit_$version.zip"
[ ! -e "$zip_path" ] || fail "$zip_path exists; remove it to rebuild"
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT
cp "watch/Output/$binary" "$manifest" "$stage"/
cp watch/Resources/icon_60x60.png "$stage/$icon"
(cd "$stage" && zip -q -r "$zip_path" .)

echo
echo "Store upload ready: $zip_path"
echo "  version          $version"
echo "  app id           $app_id"
echo "  minKernelVersion $(read_manifest minKernelVersion)"
unzip -l "$zip_path"

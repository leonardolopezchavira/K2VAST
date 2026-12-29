#!/usr/bin/env bash
# Builds K2VAST for macOS (Apple Silicon) in build-mac (or $BUILD): the app, the VST3 and the Audio Unit, in
# dist/K2VAST-<version>-macos and the same as a .zip. No ROMs go in. Signed ad hoc only, not with a developer ID.
#
#   tools/dist-mac.sh [JUCE checkout]        without it the first configure downloads JUCE
#
# On an Intel Mac it builds for both processors, because JUCE starts the VST3 while it builds, and keeps the arm64 half.
# After tools/dist-mac.sh of K2000 Reborn.
set -euo pipefail
cd "$(dirname "$0")/.."
build=${BUILD:-build-mac}
version=$(sed -nE 's/^project\(K2VAST VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
archs=arm64
[ "$(uname -m)" = arm64 ] || archs="arm64;x86_64"
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DK2VAST_BUILD_APP=ON "-DCMAKE_OSX_ARCHITECTURES=$archs" \
    ${1:+"-DFETCHCONTENT_SOURCE_DIR_JUCE=$1"}
cmake --build "$build" --parallel "$(sysctl -n hw.ncpu)" --target K2VAST_Standalone K2VAST_VST3 K2VAST_AU

built=$build/app/K2VAST_artefacts/Release
name="K2VAST-$version-macos"
out="dist/$name"
rm -rf "$out" "$out.zip"
mkdir -p "$out"
ditto "$built/Standalone/K2VAST.app" "$out/K2VAST.app"
ditto "$built/VST3/K2VAST.vst3" "$out/K2VAST.vst3"
ditto "$built/AU/K2VAST.component" "$out/K2VAST.component"
for bundle in "$out/K2VAST.app" "$out/K2VAST.vst3" "$out/K2VAST.component"; do
    program="$bundle/Contents/MacOS/K2VAST"
    [ "$archs" = arm64 ] || lipo "$program" -thin arm64 -output "$program"
    [ "$(lipo -archs "$program")" = arm64 ]
    codesign --force --sign - "$bundle"
    codesign --verify --strict "$bundle"
done
cp README.md LICENSE CHANGELOG.md docs/install.md app/resources/OFL-RobotoCondensed.txt "$out/"
# Without macOS's own file metadata: some unzip programs leave it inside the bundles, and their signatures are no longer valid.
ditto -c -k --norsrc --noextattr --keepParent "$out" "$out.zip"
echo "dist: $PWD/$out.zip"

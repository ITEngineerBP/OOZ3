#!/bin/bash
# Builds, tests and zips the Mac release. Needs macOS, Xcode command line tools and CMake 3.25+.
# Result: dist/OOZ3-<version>-macOS.zip
set -euo pipefail
cd "$(dirname "$0")/.."

VERSION=$(sed -nE 's/^project\(OOZ3 VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
BUILD=build-mac
OUT=$BUILD/OOZ3_artefacts/Release

cmake -B "$BUILD" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" --config Release --parallel 4 --target OOZ3_VST3 OOZ3_AU OOZ3Tests

echo "== Tests"
TESTS=$(find "$BUILD/OOZ3Tests_artefacts" -type f -name OOZ3Tests -perm -u+x | head -1)
"$TESTS" | tee "$BUILD/tests.txt" | tail -3

STAGE=$BUILD/stage
rm -rf "$STAGE" dist && mkdir -p "$STAGE" dist
ditto "$OUT/VST3/OOZ3.vst3" "$STAGE/OOZ3.vst3"
ditto "$OUT/AU/OOZ3.component" "$STAGE/OOZ3.component"

echo "== Sign (ad hoc) and check"
for b in OOZ3.vst3 OOZ3.component; do
    test -f "$STAGE/$b/Contents/Resources/Samples/CREDITS.md"
    lipo "$STAGE/$b/Contents/MacOS/OOZ3" -verify_arch arm64 x86_64
    codesign --force --deep --sign - "$STAGE/$b"
    codesign --verify --deep --strict "$STAGE/$b"
done

cp Resources/Fonts/BarlowSemiCondensed-OFL.txt "$STAGE/Font license.txt"
cat > "$STAGE/READ ME - How to install.txt" <<TXT
OOZ3 $VERSION for Mac (Apple silicon and Intel, VST3 and Audio Unit)

INSTALL
1. Double-click the zip to unpack it, and quit your DAW.
2. In Finder choose Go > Go to Folder and paste:  ~/Library/Audio/Plug-Ins
   Copy OOZ3.vst3 into VST3        (FL Studio, Ableton Live, Cubase and others)
   Copy OOZ3.component into Components   (Logic Pro, GarageBand)
   You only need the one your DAW uses. Create the folder if it is missing.
3. OOZ3 is not notarized by Apple yet, so macOS blocks it until you allow it.
   Only do this if you trust where you got it. Open Terminal and paste the line(s) you need:
       xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/OOZ3.vst3
       xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/OOZ3.component
4. Open your DAW and rescan plugins.

UPDATE: delete the old copy first. Back up projects that use OOZ3.
UNINSTALL: delete the two files above. Your presets stay in Documents/OOZ3/Presets.
Needs macOS 11 or later. Sample credits are inside the plugin: Contents/Resources/Samples/CREDITS.md
Font: Barlow Semi Condensed (SIL Open Font License). Built with JUCE (https://juce.com).
VST is a trademark of Steinberg Media Technologies GmbH.
TXT

ditto -c -k --norsrc "$STAGE" "dist/OOZ3-$VERSION-macOS.zip"
ls -lh dist

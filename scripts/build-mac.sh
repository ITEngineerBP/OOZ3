#!/bin/bash
# Builds, tests and packages the Mac release. Needs macOS, Xcode command line tools and CMake 3.25+.
# Result: dist/OOZ3-<version>-macOS.pkg  (double-click installer: VST3 + Audio Unit)
#         dist/OOZ3-<version>-macOS.zip  (the same installer plus a readme, for sharing)
#
# Optional, for a release macOS opens without warnings (needs a paid Apple Developer account):
#   Put "Developer ID Application" and "Developer ID Installer" certificates in the keychain, and set
#   APPLE_ID, APPLE_TEAM_ID and APPLE_APP_PASSWORD (an app-specific password) to notarize.
#   Without them, the plugins are ad hoc signed and the installer is unsigned.
set -euo pipefail
cd "$(dirname "$0")/.."

VERSION=$(sed -nE 's/^project\(OOZ3 VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
BUILD=build-mac
OUT=$BUILD/OOZ3_artefacts/Release
INSTALLER=scripts/mac-installer
NAME="OOZ3-$VERSION-macOS"

cmake -B "$BUILD" -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD" --config Release --parallel 4 --target OOZ3_VST3 OOZ3_AU OOZ3Tests

echo "== Tests"
TESTS=$(find "$BUILD/OOZ3Tests_artefacts" -type f -name OOZ3Tests -perm -u+x | head -1)
"$TESTS" | tee "$BUILD/tests.txt" | tail -3

STAGE=$BUILD/stage
PKG=$BUILD/pkg
rm -rf "$STAGE" "$PKG" dist
mkdir -p "$STAGE" "$PKG/root-vst3" "$PKG/root-au" "$PKG/components" "$PKG/resources" dist
ditto "$OUT/VST3/OOZ3.vst3" "$STAGE/OOZ3.vst3"
ditto "$OUT/AU/OOZ3.component" "$STAGE/OOZ3.component"

APP_ID=$(security find-identity -v -p codesigning 2>/dev/null \
    | sed -nE 's/.*"(Developer ID Application:[^"]+)".*/\1/p' | head -1 || true)
INST_ID=$(security find-identity -v 2>/dev/null \
    | sed -nE 's/.*"(Developer ID Installer:[^"]+)".*/\1/p' | head -1 || true)

echo "== Sign plugins (${APP_ID:-ad hoc}) and check"
for b in OOZ3.vst3 OOZ3.component; do
    test -f "$STAGE/$b/Contents/Resources/Samples/CREDITS.md"
    lipo "$STAGE/$b/Contents/MacOS/OOZ3" -verify_arch arm64 x86_64
    if [ -n "$APP_ID" ]; then
        codesign --force --deep --options runtime --timestamp --sign "$APP_ID" "$STAGE/$b"
    else
        codesign --force --deep --sign - "$STAGE/$b"
    fi
    codesign --verify --deep --strict "$STAGE/$b"
done

echo "== Build installer"
ditto "$STAGE/OOZ3.vst3" "$PKG/root-vst3/OOZ3.vst3"
ditto "$STAGE/OOZ3.component" "$PKG/root-au/OOZ3.component"
chmod +x "$INSTALLER"/scripts-*/*

component() { # <root> <identifier> <install folder> <scripts> <output>
    local plist="$PKG/$2.plist"
    pkgbuild --analyze --root "$1" "$plist"
    # Always install to the system plugin folder, never "upgrade" a copy found somewhere else.
    plutil -replace 0.BundleIsRelocatable -bool NO "$plist"
    pkgbuild --root "$1" --component-plist "$plist" --identifier "$2" --version "$VERSION" \
        --install-location "$3" --scripts "$4" "$PKG/components/$5"
}
component "$PKG/root-vst3" com.ooz3.synth.vst3 /Library/Audio/Plug-Ins/VST3 "$INSTALLER/scripts-vst3" OOZ3-VST3.pkg
component "$PKG/root-au" com.ooz3.synth.au /Library/Audio/Plug-Ins/Components "$INSTALLER/scripts-au" OOZ3-AU.pkg

sed "s/@VERSION@/$VERSION/g" "$INSTALLER/Distribution.xml" > "$PKG/Distribution.xml"
for f in "$INSTALLER"/resources/*; do
    sed "s/@VERSION@/$VERSION/g" "$f" > "$PKG/resources/$(basename "$f")"
done

SIGN_ARGS=()
[ -n "$INST_ID" ] && SIGN_ARGS=(--sign "$INST_ID" --timestamp)
productbuild --distribution "$PKG/Distribution.xml" --resources "$PKG/resources" \
    --package-path "$PKG/components" ${SIGN_ARGS[@]+"${SIGN_ARGS[@]}"} "dist/$NAME.pkg"

if [ -n "$INST_ID" ] && [ -n "${APPLE_ID:-}" ] && [ -n "${APPLE_TEAM_ID:-}" ] && [ -n "${APPLE_APP_PASSWORD:-}" ]; then
    echo "== Notarize"
    xcrun notarytool submit "dist/$NAME.pkg" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" \
        --password "$APPLE_APP_PASSWORD" --wait
    xcrun stapler staple "dist/$NAME.pkg"
    NOTARIZED=1
else
    echo "== Not notarized (no Developer ID certificates or Apple ID secrets)"
    NOTARIZED=0
fi
pkgutil --check-signature "dist/$NAME.pkg" || true

echo "== Readme and zip"
ZIPDIR=$BUILD/zip/$NAME
rm -rf "$BUILD/zip" && mkdir -p "$ZIPDIR"
cp "dist/$NAME.pkg" "$ZIPDIR/Install OOZ3.pkg"
cp Resources/Fonts/BarlowSemiCondensed-OFL.txt "$ZIPDIR/Font license.txt"
if [ "$NOTARIZED" = 1 ]; then
    OPEN_STEP="2. Double-click \"Install OOZ3.pkg\" and follow the steps."
else
    OPEN_STEP="2. Double-click \"Install OOZ3.pkg\". OOZ3 isn't notarized by Apple yet, so macOS says it
   can't check it. Only continue if you trust where you got it:
     macOS 15 or later: click Done, open System Settings > Privacy & Security, scroll down,
                        click \"Open Anyway\" next to the OOZ3 message, then confirm.
     macOS 11 to 14:    Control-click \"Install OOZ3.pkg\", choose Open, then Open again."
fi
cat > "$ZIPDIR/READ ME - How to install.txt" <<TXT
OOZ3 $VERSION for Mac (Apple silicon and Intel, VST3 and Audio Unit)

INSTALL
1. Double-click the zip to unpack it, and quit your DAW.
$OPEN_STEP
3. Enter your Mac password when the installer asks. It installs for all users:
     VST3        /Library/Audio/Plug-Ins/VST3/OOZ3.vst3            (FL Studio, Ableton Live, Cubase and others)
     Audio Unit  /Library/Audio/Plug-Ins/Components/OOZ3.component  (Logic Pro, GarageBand)
   Click Customize in the installer if you want only one of them.
4. Open your DAW and rescan plugins.
   FL Studio: Options > Manage plugins > Find installed plugins, then add OOZ3.

UPDATE
Run the new installer. It replaces the old copy for you (including one in ~/Library from the older zip).
Back up projects that use OOZ3 before updating.

UNINSTALL
Delete /Library/Audio/Plug-Ins/VST3/OOZ3.vst3 and /Library/Audio/Plug-Ins/Components/OOZ3.component
Your own presets stay in your Documents folder, under OOZ3/Presets.

GOOD TO KNOW
- Needs macOS 11 or later.
- Nothing else to install.

Sample credits: inside the plugin at Contents/Resources/Samples/CREDITS.md
Font: Barlow Semi Condensed (SIL Open Font License, see "Font license.txt").
Built with JUCE (https://juce.com). VST is a trademark of Steinberg Media Technologies GmbH.
TXT
ditto -c -k --norsrc --keepParent "$ZIPDIR" "dist/$NAME.zip"
ls -lh dist

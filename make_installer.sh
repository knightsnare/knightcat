#!/bin/bash
# Knightsnare - build a Mac installer (.pkg) for this plugin, ready for Gumroad.
# Run from Terminal inside the plugin folder:   ./make_installer.sh
#
# - Builds the plugin first if needed (universal: Apple Silicon + Intel).
# - If your Apple "Developer ID" certificates are in your keychain, the plugin and installer are signed
#   and (if you have saved notarisation credentials, see below) notarised by Apple: no warning for customers.
# - Otherwise it makes an UNSIGNED installer, clearly named, for testing only.
# - Nothing is installed on this Mac: you install from the .pkg yourself.
# - Results on your Desktop: "Knightcat Installer" folder (just the .pkg) and a separate zip ready for Gumroad.
#
# One-time notarisation setup (only if you have a Developer ID):
#   xcrun notarytool store-credentials knightsnare-notary --apple-id YOUR_APPLE_ID --team-id YOUR_TEAM_ID
#   (it asks for an app-specific password from appleid.apple.com)
set -euo pipefail
cd "$(dirname "$0")"
source installer/plugin.conf          # FOLDER TARGET PRODUCT CODE STEM
VERSION="$(sed -nE 's/^project\([A-Za-z0-9]+ VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)"
ART="build/${TARGET}_artefacts/Release"
AU="$ART/AU/$PRODUCT.component"; VST3="$ART/VST3/$PRODUCT.vst3"
OUTDIR="$HOME/Desktop"
say () { printf '\n==> %s\n' "$*"; }

# Let CMake update existing builds, including single-architecture builds.
say "Building $PRODUCT $VERSION (universal)"
cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release --target "${TARGET}_AU" "${TARGET}_VST3" -j "$(sysctl -n hw.ncpu)"

# Some versions of lipo accept only one architecture per verification.
for B in "$AU" "$VST3"; do
  for arch in arm64 x86_64; do
    if ! lipo "$B/Contents/MacOS/$PRODUCT" -verify_arch "$arch"; then
      echo "Could not verify $arch in $B" >&2
      exit 1
    fi
  done
done
echo "Universal binaries OK (Apple Silicon + Intel)"

APP_ID="$(security find-identity -v -p codesigning 2>/dev/null | sed -nE 's/.*"(Developer ID Application: [^"]+)".*/\1/p' | head -1)"
INST_ID="$(security find-identity -v 2>/dev/null | sed -nE 's/.*"(Developer ID Installer: [^"]+)".*/\1/p' | head -1)"
if [ -n "$APP_ID" ] && [ -n "$INST_ID" ]; then MODE=SIGNED; else MODE=UNSIGNED; fi

say "Signing the plug-ins ($MODE)"
WORK="$(mktemp -d)"; trap 'rm -rf "$WORK"' EXIT
for B in "$AU" "$VST3"; do
  ditto "$B" "$WORK/$(basename "$B")"
  if [ "$MODE" = SIGNED ]; then
    codesign --force --deep --options runtime --timestamp --sign "$APP_ID" "$WORK/$(basename "$B")"
  else
    codesign --force --deep --sign - "$WORK/$(basename "$B")"
  fi
  codesign --verify --deep --strict "$WORK/$(basename "$B")"
done

say "Building the installer"
stage () {   # kind bundle subfolder
  local root="$WORK/root_$1"
  mkdir -p "$root/Library/Audio/Plug-Ins/$3"
  ditto "$WORK/$(basename "$2")" "$root/Library/Audio/Plug-Ins/$3/$(basename "$2")"
  find "$root" -type d -exec chmod 755 {} \;
  pkgbuild --analyze --root "$root" "$WORK/$1.plist" >/dev/null
  plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/$1.plist"     # always install to /Library/Audio/Plug-Ins
  if [ "$1" = au ]; then
    pkgbuild --root "$root" --component-plist "$WORK/$1.plist" --identifier "$STEM.$1" --version "$VERSION" \
             --install-location / --scripts installer/scripts_au "$WORK/$1.pkg"
  else
    pkgbuild --root "$root" --component-plist "$WORK/$1.plist" --identifier "$STEM.$1" --version "$VERSION" \
             --install-location / "$WORK/$1.pkg"
  fi
}
stage au   "$AU"   Components
stage vst3 "$VST3" VST3
mkdir -p "$WORK/res"
sed -e "s/@PRODUCT@/$PRODUCT/g" -e "s/@VERSION@/$VERSION/g" installer/welcome.html > "$WORK/res/welcome.html"
cp installer/conclusion.html "$WORK/res/"
cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>$PRODUCT $VERSION</title>
    <organization>com.knightsnare</organization>
    <welcome file="welcome.html" mime-type="text/html"/>
    <conclusion file="conclusion.html" mime-type="text/html"/>
    <domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>
    <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64" rootVolumeOnly="true"/>
    <os-version min="11.0"/>
    <choices-outline><line choice="au"/><line choice="vst3"/></choices-outline>
    <choice id="au" title="Audio Unit (Logic Pro, GarageBand, Ableton, ...)" description="Installs $PRODUCT.component to /Library/Audio/Plug-Ins/Components"><pkg-ref id="$STEM.au"/></choice>
    <choice id="vst3" title="VST3 (Ableton, Cubase, Studio One, Reaper, Bitwig, ...)" description="Installs $PRODUCT.vst3 to /Library/Audio/Plug-Ins/VST3"><pkg-ref id="$STEM.vst3"/></choice>
    <pkg-ref id="$STEM.au" version="$VERSION">au.pkg</pkg-ref>
    <pkg-ref id="$STEM.vst3" version="$VERSION">vst3.pkg</pkg-ref>
</installer-gui-script>
XML
PKG="$WORK/$PRODUCT $VERSION Installer.pkg"
if [ "$MODE" = SIGNED ]; then
  productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" --package-path "$WORK" --sign "$INST_ID" --timestamp "$PKG"
else
  productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" --package-path "$WORK" "$PKG"
fi

NOTARISED=no
if [ "$MODE" = SIGNED ]; then
  if xcrun notarytool history --keychain-profile knightsnare-notary >/dev/null 2>&1; then
    say "Sending to Apple for notarisation (usually 1-5 minutes)"
    xcrun notarytool submit "$PKG" --keychain-profile knightsnare-notary --wait
    xcrun stapler staple "$PKG"
    xcrun stapler validate "$PKG"
    NOTARISED=yes
  else
    echo "!! No notarisation profile 'knightsnare-notary' found - see the one-time setup at the top of this script."
  fi
  pkgutil --check-signature "$PKG" | head -4
  spctl --assess --type install --verbose=2 "$PKG" || true
fi

say "Installer folder + Gumroad zip"
INSTDIR="$OUTDIR/$PRODUCT Installer"
rm -rf "$INSTDIR"; mkdir -p "$INSTDIR"
cp "$PKG" "$INSTDIR/"                                  # the installer folder holds only the .pkg
PACK="$WORK/pack"; mkdir -p "$PACK"; cp "$PKG" "$PACK/"
if [ "$MODE" = SIGNED ] && [ "$NOTARISED" = yes ]; then
  cp installer/README_signed.txt "$PACK/READ ME.txt"; NAME="${FOLDER}_${VERSION}_Mac.zip"
else
  cp installer/README_unsigned.txt "$PACK/READ ME FIRST.txt"; NAME="${FOLDER}_${VERSION}_Mac_UNSIGNED-TEST-ONLY.zip"
fi
( cd "$PACK" && shasum -a 256 *.pkg > SHA256.txt && rm -f "$OUTDIR/$NAME" && zip -q -r "$OUTDIR/$NAME" . )

echo
echo "-------------------------------------------------------------"
if [ "$MODE" = SIGNED ] && [ "$NOTARISED" = yes ]; then
  echo " INSTALLER:          ~/Desktop/$PRODUCT Installer/$(basename "$PKG")"
  echo " READY FOR GUMROAD:  ~/Desktop/$NAME"
  echo " Signed with: $APP_ID"
  echo " Notarised and stapled by Apple - customers get no warning."
else
  echo " TEST BUILD ONLY:  ~/Desktop/$PRODUCT Installer  and  ~/Desktop/$NAME"
  [ "$MODE" = SIGNED ] && echo " Signed but NOT notarised (set up notarisation, see top of this script)." \
                       || echo " No Developer ID certificates found in your keychain - this installer is UNSIGNED."
  echo " Don't upload this one to Gumroad: customers would see an Apple warning."
fi
echo " Nothing was installed on this Mac. Double-click the .pkg to install."
echo "-------------------------------------------------------------"

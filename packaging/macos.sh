#!/bin/bash
# Packs a built binary as CopyCan.app inside a .dmg.
#
#   packaging/macos.sh BINARY VERSION OUT.dmg
set -euo pipefail
cd "$(dirname "$0")/.."
bin=$1 version=$2 out=$3
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
app=$stage/CopyCan.app/Contents
mkdir -p "$app/MacOS" "$app/Resources"
cp "$bin" "$app/MacOS/CopyCan"
cp assets/CopyCan.icns "$app/Resources/"
cat > "$app/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>CopyCan</string>
    <key>CFBundleDisplayName</key><string>CopyCan</string>
    <key>CFBundleIdentifier</key><string>com.copycan.app</string>
    <key>CFBundleVersion</key><string>$version</string>
    <key>CFBundleShortVersionString</key><string>$version</string>
    <key>CFBundleExecutable</key><string>CopyCan</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleIconFile</key><string>CopyCan</string>
    <key>LSMinimumSystemVersion</key><string>15.0</string>
    <key>LSUIElement</key><true/>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST
# Signed without an identity: Apple Silicon refuses to run a bundle with no signature at all.
codesign --force --sign - "$stage/CopyCan.app"
ln -s /Applications "$stage/Applications"
hdiutil create -volname CopyCan -srcfolder "$stage" -ov -format UDZO "$out"

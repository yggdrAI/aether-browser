#!/bin/bash
# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
# Signs an application and makes a disk image:  packaging/macos/pack.sh aether.app OUT_DIR
# Without a certificate the signature is ad hoc: it runs where it was built, elsewhere macOS warns.
set -euo pipefail
app=$1; out=$2; here=$(cd "$(dirname "$0")" && pwd)
version=$(/usr/libexec/PlistBuddy -c "Print CFBundleShortVersionString" "$app/Contents/Info.plist")
dmg="$out/aether-browser-$version-macos-$(uname -m).dmg"
identity=-; options=()
if [ -n "${CERT:-}" ]; then
  chain=$RUNNER_TEMP/build.keychain; pass=$(openssl rand -hex 16)
  trap 'security delete-keychain "$chain" || true; rm -f "$RUNNER_TEMP/cert.p12"' EXIT
  base64 -D <<<"$CERT" > "$RUNNER_TEMP/cert.p12"
  security create-keychain -p "$pass" "$chain"
  security unlock-keychain -p "$pass" "$chain"
  security import "$RUNNER_TEMP/cert.p12" -k "$chain" -P "$CERT_PASSWORD" -T /usr/bin/codesign
  security set-key-partition-list -S apple-tool:,apple: -s -k "$pass" "$chain" >/dev/null
  security list-keychains -d user -s "$chain" login.keychain
  identity=$IDENTITY; options=(--options runtime --timestamp)
fi
# From the inside out. The engine's helper needs memory it may write and run, for JavaScript.
helper=$(find "$app" -name QtWebEngineProcess.app -type d | head -1)
find "$app/Contents" \( -name '*.dylib' -o -name '*.so' \) -type f -exec codesign --force "${options[@]}" -s "$identity" {} +
codesign --force "${options[@]}" --entitlements "$here/helper.entitlements" -s "$identity" "$helper"
find "$app/Contents/Frameworks" -maxdepth 1 -name '*.framework' -exec codesign --force "${options[@]}" -s "$identity" {} \;
codesign --force "${options[@]}" --entitlements "$here/app.entitlements" -s "$identity" "$app"
codesign --verify --deep --strict "$app"
"$app/Contents/MacOS/aether" --version
stage=$(mktemp -d); cp -R "$app" "$stage/AETHER.app"; ln -s /Applications "$stage/Applications"
hdiutil create -volname AETHER -srcfolder "$stage" -format UDZO -ov "$dmg"
if [ -n "${CERT:-}" ]; then
  codesign --timestamp -s "$identity" "$dmg"
  xcrun notarytool submit "$dmg" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM" --password "$APPLE_PASSWORD" --wait
  xcrun stapler staple "$dmg"
fi

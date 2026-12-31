#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
set -euo pipefail
repo=${GITHUB_REPOSITORY:-yggdrAI/aether-browser}
commit=${GITHUB_SHA:-$(git rev-parse HEAD)}
apk="AETHER-${VERSION_CODE:?Specify VERSION_CODE}.apk"
digest=$(sha256sum "dist/$apk" | cut -d' ' -f1)
cat <<NOTES
## [Download $apk](https://github.com/$repo/releases/download/android-current/$apk)

For **Android 9 or newer**. Keep Android System WebView up to date. The source archives in Assets are for developers.

### Install on a phone

1. Open the APK link above on your phone and tap the downloaded file.
2. If Android asks, open **Settings → Allow from this source** for the browser or file manager you used. Return to the installer.
3. Tap **Install**, then **Open**. You can turn off that permission after installation.

### Update an existing installation

- **Automatic checks** — From build 2 onward, AETHER checks GitHub on launch or resume when six hours have passed since the last successful check. Build 4 also checks every six hours while open. Tap **Download** when prompted. If asked, allow installs from AETHER, return and tap **Update**.
- **Check now** — Open **⋯ → App updates**, enter \`$repo\` and tap **Save and check**. This also enables checks on build 1. Save an empty field to disable automatic checks.
- **Manual upgrade** — Open the APK above and tap **Update**. Keep your existing installation to preserve bookmarks and settings.
- **From a computer** — With Android debugging set up, run \`adb install -r $apk\`.

AETHER verifies the APK checksum, package name, version and signing certificate before opening Android’s installer. Android requires your confirmation.

### Build details

- [Source for build $VERSION_CODE](https://github.com/$repo/tree/$commit) · [Android features and limitations](https://github.com/$repo/blob/$commit/android/README.md) · [Linux installation](https://github.com/$repo/blob/$commit/README.md#install)
- SHA-256 \`$digest\`
NOTES

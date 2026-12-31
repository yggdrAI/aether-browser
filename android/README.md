<!-- SPDX-FileCopyrightText: 2026 AETHER contributors -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# AETHER for Android

Install the highest numbered APK from [AETHER for Android](https://github.com/yggdrAI/aether-browser/releases/tag/android-current) on Android 9 or newer. The APK uses Android System WebView, which should be kept updated. Build 2 and later check this public repository for updates by default. If you installed build 1, install the newer APK over it or enter `yggdrAI/aether-browser` under **⋯ → App updates**.

The bottom bar has back, forward, new tab, open tabs and menu controls. Tap the shield to change tracker blocking or JavaScript globally. Searches use DuckDuckGo and support the desktop search shortcuts. Only the active WebView is kept alive. Tabs restore their last URLs, so switching can discard form input, scroll position and back history. The app stores bookmarks, open URLs and up to 200 recent visits locally. Clearing history leaves tabs, cookies and site storage intact.

This mobile version uses a small tracker domain list. It does not include the desktop Rust filter engine, private profiles, workspaces, extensions, assistant, password vault or the full desktop settings. Explicit HTTP URLs are allowed. Bare domains default to HTTPS.

## Configure automated releases for maintainers

Without signing secrets, CI checks the APK build and skips publishing. Maintainers can still upload locally signed APKs to the same release.

1. Use a public GitHub repository for this project. Only trusted people should be able to push to `main` or change its workflows. Keep GitHub Actions enabled. The workflow needs permission to write releases.
2. **Back up the entire ignored directory `android/.signing/` securely.** It contains the private key and its password. Losing the key prevents upgrading existing installations. Never commit, share or attach these files to releases.
3. For the APK built here, run the following once from this checkout, replacing the repository name. This sends the existing key and password to that repository's Actions secrets. Only do this for a repository you control. Do not overwrite an existing app's signing secrets.

   ```sh
   repo=OWNER/REPOSITORY
   base64 -w0 android/.signing/aether.p12 | gh secret set ANDROID_KEYSTORE_BASE64 --repo "$repo"
   gh secret set ANDROID_STORE_PASSWORD --repo "$repo" < android/.signing/password
   ```

4. Push the Android sources, resources, license, ignore rules and `.github/workflows/android.yml` to `main`. Each push runs the tests, signs a new APK and uploads it to the rolling `android-current` prerelease. A manual workflow run on main also works. Keep the workflow run counter increasing. The version code is the run number plus one. If the workflow is recreated, raise the offset to exceed all published builds. The two highest numbered APKs are retained.
5. To switch repositories, open **⋯ → App updates**, enter `OWNER/REPOSITORY` and select **Save and check**. GitHub-built APKs default to their build repository on fresh installs. Saving an empty field disables automatic checks.

AETHER checks the public GitHub Releases API on launch or resume when six hours have passed since a successful check. Failed automatic checks retry on a later resume after 15 minutes. Checking contacts GitHub directly. The user approves the download. AETHER checks GitHub's SHA-256 digest, the package ID, the higher version code and the installed signing certificate before opening the Android installer. Android can ask to allow installations from AETHER and requires confirmation. There is no background service or silent installation.

## Build and test

On Linux, use JDK 21 on PATH, OpenSSL, librsvg (`rsvg-convert`), and an Android SDK with `platforms;android-36` and `build-tools;36.0.0`. Set `ANDROID_HOME` to the SDK.

```sh
android/build.sh
# Optional preconfigured build for a specific repository
GITHUB_REPOSITORY=OWNER/REPOSITORY VERSION_CODE=2 android/build.sh
```

The build runs Java assertion tests, packages the app, signs it and verifies the output in `dist/`. The first local build creates a key if none exists. Restore the original signing directory before building on another computer. CI requires a PKCS12 keystore path in `KEYSTORE` with its password in `STORE_PASSWORD`.

To test a published update, install an earlier build signed with the same key, bookmark a page, use **Save and check**, accept the prompts and verify the new version in **App updates** and the saved bookmark. Recheck to confirm there is no repeated prompt.

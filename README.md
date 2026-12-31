# AETHER

A desktop web browser for Linux that puts blocking, script control and memory use in your hands.
It uses the Chromium engine through Qt WebEngine; the interface is QML, the logic C++20, and the
request filter Brave's `adblock-rust`.

Version 0.3.0 is an early release: usable, tested on one computer (Linux), not yet by many people.

![New tab](docs/screenshots/newtab.png)
![AETHER Shield](docs/screenshots/shield.png)
![Performance](docs/screenshots/performance.png)

## Features

- **Browsing:** tabs at the side or on top, tab groups, split view, session restore with each tab's history, saved sessions, bookmarks, history, downloads, reader view, find, zoom, private windows, profiles, search keywords (`!w black holes`)
- **Command palette** (Ctrl+K): commands, tabs, settings, bookmarks and history in one field; all shortcuts can be changed
- **AETHER Shield:** blocks ads, trackers, dangerous sites, pop-ups and redirects with EasyList, EasyPrivacy, uBlock Origin's and your own lists; hides leftover ad spaces and removes tracking codes from links
- **Script control:** allow or block single domains per site, for now or for good, remove parts of a page by pointing at them, block single script files, and “Fix site” when a page breaks
- **Sites and media:** settings for YouTube, X, ChatGPT, Claude and Gemini; a media panel with speed, amplifier, picture settings and repeating a part
- **Control:** limits for memory and processor, and web apps that stay open beside the page
- **Private windows** that know nothing of each other, hide when you look away, and close by themselves if wanted
- **Workspaces:** groups of tabs with their own bookmarks, accent, shield level and, if wanted, a separate profile
- **Performance:** encrypted DNS that avoids slow routers, HTTP/3, unused tabs pause and later sleep
- **Privacy:** HTTPS first, no third-party cookies, tracker cookies deleted hourly, less fingerprinting, Global Privacy Control, per-site permissions, no telemetry
- **Yours:** colours and background that follow your wallpaper, 19 looks, arrangement of the window, new tab page, accent, background, frosted glass, corners, typeface, text size, high contrast, contents of toolbar, sidebar and menus; settings have a search
- **Passwords** and your details for forms in the secret store of your desktop; **import** of bookmarks, history, passwords and sign-ins from Brave, Chrome, Edge, Opera, Vivaldi, Firefox, Zen and others
- **Assistant,** off until you set one up: Claude, or any OpenAI-compatible server including one on this computer

## Install

[Download AETHER for Android 9 or newer](https://github.com/yggdrAI/aether-browser/releases/tag/android-current). Choose the highest numbered APK. See [mobile features and updates](android/README.md).

Arch and CachyOS:

```sh
cd packaging/cachyos
makepkg -s                                   # builds and runs the tests
sudo pacman -U aether-browser-*.pkg.tar.zst  # installs
```

Other systems: see [BUILD.md](docs/BUILD.md).

## Command line

```
aether [addresses, files or search terms]
aether --private | --new-window | --profile development | --workspace research
aether --safe-graphics     without the graphics card
aether --version
```

A second start hands its addresses to the running browser.

## Measurements

From `scripts/benchmark.py` on 28 December 2026: Ryzen 7 7840HS, Radeon iGPU, 14 GiB usable memory,
nested Hyprland 0.57 session, Qt WebEngine 6.140.1, local test pages, no filter lists loaded. Medians of
5 starts, two runs of each version in turn:

| | 0.1.0 | 0.2.0 |
|---|---|---|
| Start until the window shows | 280, 300 ms | 270, 290 ms |
| Start until the first page is loaded | 390, 420 ms | 390, 430 ms |
| Memory, 1 tab | 300, 299 MB | 310, 307 MB |
| Memory, 10 loaded tabs | 445, 446 MB | 475, 454 MB |
| Processor, idle with 10 loaded tabs | 1.1, 1.1 % of one core | 1.7, 1.0 % |

Real sites depend on the network (`scripts/pageload.py`, both versions in turn). While the router took
about 5 s to look up a name, the median first paint of four sites on a fresh profile went from 5.4 s to
0.7 s, and the complete load from 14.8 s to 1.7 s. While the router answered in about 0.01 s, both
versions were about equally fast; encrypted DNS then costs about 0.1 s for the first name.

The test pages are small and come from one site, so they share a process. Ten real sites need much
more. There is no comparison with other browsers, because none was measured.

## Limitations

- **No DRM video.** Netflix, Spotify's web player and similar services need Widevine, which is not included.
- **Extensions** only in part: from a file or folder, without a store or updates. Content scripts are tested; much else may not work.
- **Import:** passwords of Firefox and its relatives only through the file they export. Some sites, such as Google, ask you to sign in again.
- **Memory and processor limits** act on background tabs only. There is no limit for the network; the engine offers none.
- **No picture-in-picture** (this build of Qt WebEngine has it switched off), no sync, no interface for passkeys.
- **Inline scripts** cannot be blocked one by one, only all JavaScript of a site.
- **YouTube:** no ads in the four commercial videos played in a test, but YouTube makes such videos wait 15 to 20 seconds. Switching the Shield off for the site ends the wait and brings the ads back. YouTube changes often; this can stop working any day.
- Fingerprinting protection changes canvas, audio, graphics and hardware values. It makes recognition harder, not impossible. X (x.com, twitter.com) gets the real values, since altered ones can make it refuse a sign-in.
- Windows and macOS: not built or tested.
- A workspace's shield level applies per site: with one site open in two workspaces of different levels, the one that navigated last counts.
- Typed text is recognised in ordinary form fields; unusual editors may not keep a tab awake.
- The browser engine is updated by your distribution. Keep `qt6-webengine` up to date.

## More

[Architecture](docs/ARCHITECTURE.md) · [Build](docs/BUILD.md) · [Privacy](docs/PRIVACY.md) · [Security](docs/SECURITY.md) · [Decisions](docs/DECISIONS.md) · [What has to work](docs/ACCEPTANCE.md) · [Releasing](docs/RELEASING.md) · [Contributing](CONTRIBUTING.md) · [Changelog](CHANGELOG.md) · [To do](TODO.md)

Licence: [Apache-2.0](LICENSE); parts by others keep theirs, see [ATTRIBUTION.md](ATTRIBUTION.md). [Name and logo](TRADEMARKS.md).
Filter lists belong to their authors and are downloaded, not included.

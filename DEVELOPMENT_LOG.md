# Development log

## 2026-12-28 – First complete version

**Checked**
- 10 of 10 test programs pass, among them the whole browser with real input against a local server:
  rendering, blocking, script rules, cookies, pop-ups, redirects, permissions, dialogs, downloads, crash of a
  page, sleeping tabs, private windows, workspaces, every internal page, no QML warnings.
- In a nested Hyprland with the Radeon: Wikipedia, GitHub, The Guardian and example.com; three lists with
  157,614 rules downloaded; second start forwards; private and profile windows; restore after a hard kill;
  clean end on SIGTERM; `--safe-graphics` and the automatic fallback use no graphics engine; XWayland.
- Page processes run in their own user, process and network namespaces with seccomp.
- `makepkg` builds the package and passes the tests in it. The package has not been installed.

**Found and fixed on the way**
- Pages stayed blank on first load behind the mask for rounded corners; the mask is gone.
- Pages without a title at first were missing from the history.
- The NVIDIA card was kept awake although it drew nothing.
- SIGTERM, as sent at logout, counted as a crash.
- All processes were labelled “Interface” on the performance page.

**Not checked:** other computers and desktops, NVIDIA rendering, screen sharing, camera, real notifications,
long sessions over days.

## 0.2.0, 29 December 2026
- Slow pages came from slow DNS, not from filtering (1–5 µs per request in `filter_bench`). Chromium's own fallback mode asks the system first, so `DnsGuard` does the falling back.
- View scripts set during a navigation to another site reach the next page only. Scripts on the profile arrive in time.
- The engine crashes on a script's answer for a view being taken down. `WebTab.whenQuiet` waits for open answers; `survivesLateAnswers` covers it.
- YouTube: asking the player to load again as another client did not shorten the wait. uBlock Origin's answer needs code from the list, which AETHER does not run.
- Checked by hand: BBC, Guardian, Wikipedia, python.org, Stack Overflow, Daily Mail, Independent, Speedtest, GitHub login, YouTube.

**Not checked:** real secret store (tests use memory), real Claude service (tests use a local stand-in), import from real profiles, other computers.

## 0.3.0, 29 December 2026
- Kept Qt WebEngine after comparing it with Chromium, Brave Core and CEF; see docs/DECISIONS.md.
- Two builds in different folders gave the same program. Before, it held paths of the home folder (Rust) and a time (Qt resources).
- `webcheck.py`: 18 of 18 with the program from the package. Reddit's one script error is its error reporting, blocked.
- osv.dev knew no weakness in the 60 crates. A trial release was made, signed and verified, and the Rust part built offline from its source archive.
- Offscreen, in turn with 0.1.0, two runs each: first page 850, 870 ms before and 460, 960 ms now; memory with 10 tabs 507, 527 and 528, 528 MB. The spread between runs is larger than any difference.

**Not checked:** CI itself, since there is no public repository; installing the package; macOS and Windows.

## 0.4.0, 29 December 2026
- Lists that are made anew at each update go through `Rows`, which keeps the items. The activity list inserts only new entries, by their serial number.
- Offscreen, one new blocked request per update, two runs each: overview 3.5 ms before and 1.0 ms now, activity list 32 ms and 2.3 ms.
- `pagesFitTheWindow` opens pages with content at 1360, 640 and 640 pixels with the wide sidebar, and fails on text that is cut off or squeezed.
- `Frost` looks at a picture of the window (`Frosting`) that is taken once when a menu opens and let go when it closes. The window lets go of it before it is deleted (`dropGlass`); without that Qt crashed.
- Offscreen Qt draws without a graphics card, so the tests see only the solid stand-in. For the real glass: `AETHER_TEST_ON_SCREEN=1 QT_QPA_PLATFORM=wayland build/tests/tst_app glass`. This also showed that `corner.vert` lacked its batchable variant.
- Links ahead use the engine's speculation rules, which work on HTTPS only. Left out: links with a query, and words such as logout, delete or cart. From click to first paint with a server that takes 200 ms, pointer resting 0.5 s, 24 clicks each: 230 ms before, 20 ms now.
- Real sites (3 sites, 2 rounds) and start (8 each, 400 ms before, 386 ms now) did not change beyond the noise. Extra engine features (spare renderer for each site, shared dictionaries) gave no clear gain in one round and were left out. The engine already uses the graphics card for drawing.

**Not checked:** split view at the smallest width, the glass on NVIDIA, Windows and macOS.

## 0.5.0, 29 December 2026
- `Desktop` reads the notes of wallpaper programs; the one changed last wins. `BackdropProvider` blurs the picture once when it is loaded, so the glass costs nothing while drawing.
- Content that is not on screen is skipped (`content-visibility`). Synthetic conversation with 500 answers and 106,000 elements, a new layout after a change of width, median of 9, two runs: 257 and 277 ms before, 3 ms now.
- YouTube listens to the buttons of its player only some time after the video has begun; `sites.js` tries until the setting is in place. Checked on the real site, signed out: quality, speed, theatre mode, next video off, suggestions, comments, Shorts in the search.
- Sound from another site turns silent when it goes through Web Audio, so the panel amplifies only sound of the page itself.
- Start, 8 each in turn: 441 ms with 0.4.0, 445 ms now.
- On a hidden workspace of Hyprland clicks and new frames reach the test window unreliably; older tests fail there as well.

**Not checked:** the tools for X, ChatGPT, Claude and Gemini while signed in; the import from a real profile (tests use made-up files); wallpapers of KDE, GNOME and the programs other than mono-wall and hyprpaper; NVIDIA.

## 0.5.1, 29 December 2026
- Sliding panels were jerky because the page was resized with them at every step. `Room` reserves the space: at once when something comes, after it has gone when it leaves. The test `motion` counts the resizes (one each).
- Everything takes its times from `Theme`, so switching animations off, or the system's reduced motion, still stops all of it. Nothing moves before `Theme.settled`, to keep the start quick.
- `tst_app film` with `AETHER_SHOTS` saves nine pictures of each transition. It showed what no test did: icons seen through the sliding panel, switches flipping as a page opened, the plus sign crossing a closing tab.
- Rows of tabs are placed at once and only drawn on their way (`Glide`), so clicks always meet the right tab.
- A window on a hidden workspace gets no frames, and lists place their rows only when a frame is drawn. Tests there have to grab the window first; overlapping tabs seen there were no fault.
- **Not checked:** the frame rate on a visible window with the graphics card.

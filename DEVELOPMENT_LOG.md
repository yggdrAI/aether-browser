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

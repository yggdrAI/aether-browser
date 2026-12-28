# What has to work

`ctest` runs everything named `tst_` or `app-` without the internet. `scripts/webcheck.py` needs it.

| | Checked by |
|---|---|
| Starts on its own | `scripts/benchmark.py`, `scripts/webcheck.py` |
| Websites, also with much JavaScript | `webcheck` (GitHub, OpenStreetMap, Excalidraw, Reddit, MDN, React, Google, Wikipedia, BBC) |
| Tabs and windows | `app-split`, `app-data`, `app-history` |
| Navigation and history | `app-browsing`, `app-history` |
| Downloads | `app-data` (unsafeDownloads) |
| Cookies and sessions | `app-shield` (thirdPartyCookies), `app-history` (savedSessions) |
| Private windows | `app-data` (privateWindowsLeaveNothing) |
| HTTPS and certificates | `webcheck` (expired, wrong host, self-signed, unknown issuer; a good one as control) |
| Hardware acceleration | by hand at `chrome://gpu`; Radeon 780M, Wayland |
| Sandbox and site isolation | `webcheck`, read from the kernel |
| Extensions | `app-private` (addsAnExtension): content script from a signed package |
| Blocking | `tst_shield`, `app-shield`, `app-protection` |
| Forms and passwords | `app-private` |
| Interface | `app-pages`, `app-keys`, `app-split` |
| Updates | `tst_updates` with `scripts/release.py` |
| Licences | `licences`, `reuse lint` in CI |

# Decisions

## 1. The engine: Chromium through Qt WebEngine (29 December 2026)

| | Web, sandbox | Extensions | Filtering | To build and keep up | Existing AETHER code |
|---|---|---|---|---|---|
| **Qt WebEngine** | Chromium's | content scripts and part of the API | own, with adblock-rust | installed by the distribution; minutes | kept |
| Chromium | Chromium's | all | to be added | about 100 GB and hours per build; a merge every few weeks | interface to be rewritten |
| Brave Core | Chromium's | all | built in | as Chromium, and Brave's services to be removed at each merge | interface to be rewritten |
| CEF | Chromium's | few | own | ready builds, prompt updates | web layer to be rewritten; not made for Qt Quick |

Stay with Qt WebEngine. It *is* Chromium, with its sandbox and site isolation, and everything built so far keeps
working. A fork is a duty for a team: security fixes have to be merged and shipped within days, for ever. The machine
this is developed on (14 GiB memory, 102 GB free) is below what a Chromium build needs.

**The price:** fixes come later than in Chrome. On the day of this decision the engine was Chromium 140 with security
fixes up to 158.0.8127.89, and Brave shipped 159. Also missing: picture-in-picture, the full extension API, DRM video.

**Look again** if fixes fall behind by more than two versions, if full extensions become a must, or if there are
people and build machines for a fork. Only `ui/browser/WebTab.qml`, `core/browser/Profiles`, `RequestInterceptor`
and `Network` speak to the engine, so CEF would be the first alternative to try.

## 2. Licence: Apache-2.0 for AETHER's own code (29 December 2026)

Before, it was MPL-2.0, and nothing had been published. Parts by others keep their licences. Apache-2.0 goes with all of them:
MPL-2.0 asks only for the source of its own files, which are unmodified; the LGPL libraries are linked at run time
and can be replaced.

## 3. Updates come from the package manager (29 December 2026)

AETHER can check signed releases, but does so only in builds that were given an address and a key. It never installs
anything itself: that needs root, which a browser should not have.

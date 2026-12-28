# Architecture

```
filtering/rust-engine   adblock-rust behind a small C interface
core/                   C++ logic without any user interface
  storage/              SQLite database, settings
  browser/              tabs, workspaces, address bar, history and bookmarks, shortcuts, profiles
  privacy/              filter lists, Shield, site rules, request interceptor, permissions
  performance/          process measurements, suspension policy
  downloads/  platform/
app/                    start-up, windows, single instance, notifications
ui/                     QML module Aether.UI: themes, components, browser, sidebar, pages, settings
tests/                  unit tests; integration/ drives the whole browser
```

`core` knows nothing of `ui`. `App` creates the objects of `core` and registers them for QML as
singletons in the module `Aether.Core`. Each window has a C++ `BrowserWindow` holding its tab models;
`ui/browser/BrowserWindow.qml` draws it.

## A request

1. Chromium asks the profile's `RequestInterceptor` about each request, on the UI thread.
2. `Shield::decide` takes the first answer from: level “off” · site rules, temporary before stored and
   specific before general · own filter rules · ads · trackers · social · script policy.
3. The result goes to the page's report and the statistics. Private windows raise the totals only; no site is recorded.

Lists are compiled on a worker thread and cached in compiled form under the SHA-256 of their text.
A pattern filter never runs code: scriptlet rules are dropped.

## Tabs

`TabModel` holds the state of a tab, `WebTab.qml` its view. A view exists only once a tab was opened.
States: `unloaded`, `active`, `frozen` (paused), `discarded` (asleep). `SuspensionPolicy` is a pure
function from facts to a state, so every rule in it is tested without a browser.

Pages like `aether://settings` are drawn by QML and are not web pages; no website can open them.

## Decisions worth knowing

- **Rounded page corners are drawn over the page.** Masking the web view through a layer costs a render
  pass per frame and went blank when Chromium replaced its surface.
- **The NVIDIA driver is not loaded** when only another card has a screen; loading it keeps the card
  awake. Set `__NV_PRIME_RENDER_OFFLOAD=1` or any other driver variable to choose yourself.
- **After two failed starts in a row** the next one runs without the graphics card.
- `AETHER_TRACE=1` prints start-up times.

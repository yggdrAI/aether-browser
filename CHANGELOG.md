# Changelog

## 0.5.1 – not released yet

**Animations:** redone everywhere. A page beside a sliding panel is laid out once instead of at every step. Tabs, groups,
panels, messages and the find bar leave as smoothly as they come; what is chosen glides to its new place; menus grow from
where they were opened; pages of AETHER and sections of the settings arrive softly; colours blend into each other.
**New:** a style for animations: smooth, lively or calm (Settings, Appearance).
**Fixed:** signing in with Google, which refused AETHER with “This browser or app may not be secure”. X no longer gets
altered canvas, sound and hardware values, which can make it refuse a sign-in; blocking stays on there.

## 0.5.0 – not released yet

**Looks:** AETHER can match the desktop: light or dark, colours and a blurred copy of the wallpaper, and it changes with
them. 19 looks, five of them light. Its own pages are glass too; blur and dimming can be set.
**Sites:** settings for YouTube (quality, speed, theatre mode, Shorts, suggestions, comments), X (followed accounts first,
wide timeline, trends, offers, numbers) and wide conversations in ChatGPT, Claude and Gemini. Long pages there are laid
out only where you look.
**Media:** a panel for any video or sound: speed, louder than 100 %, even loudness, picture settings, zoom, mirror,
repeating a part, filling the tab, and the other tabs with sound.
**Blocking:** point at a part of a page to remove it; block single scripts; the level “Gentle”, which “Fix site” tries
before it switches the Shield off; lists against advertising servers and phishing, and optional ones against cookie banners.
**Private windows:** each has its own cookies; a new identity with one click; pages are hidden while another program is in
front; closing by itself, a stricter Shield and an own search engine if wanted.
**Import:** passwords and sign-ins from browsers based on Chromium, sign-ins from Firefox and its relatives, password
files (CSV), and more browsers, among them Opera GX, Zen and LibreWolf.
**Control:** limits for memory and processor, the hottest tabs, and web apps that stay open beside the page.

## 0.4.0 – 2026-12-29

**New:** frosted glass behind menus, panels and the cards of the new tab page; a bookmarks bar; a bar of icons with side
panels, left or right; three arrangements to start from; new backgrounds and your own picture for the new tab page,
where every part can be switched off; settings for blur, tint, spacing, typeface, tab width and speed of animations;
videos can be kept from starting by themselves; settings can be saved to a file and loaded.
**Changed:** tabs are on top unless chosen otherwise (Settings, Layout). A redesigned interface; the Shield overview is one dashboard; small windows get a slim sidebar, and all
pages and settings adapt to the width.
**Faster:** links of the same site are fetched when the pointer rests on them. Open pages draw only what changed; an update of the Shield's activity list costs a fraction of before.
**Fixed:** the round corners of pages were not drawn with a graphics card (OpenGL); the rules for sites were never listed on the Shield page.

## 0.3.0 – 2026-12-29

**New:** filling in contact details, a question when a page wants to be printed, signed updates for builds with an
address, security fix level of the engine under About.
**Project:** Apache-2.0 for AETHER's own code, notices and SBOM in the package, licence and advisory checks, CI,
reproducible builds, a check against the real web.
**Fixed:** the program contained the home folder of whoever built it; licence texts of the Rust packages were missing.

## 0.2.0 – 2026-12-29

**Faster:** encrypted DNS with a fallback, HTTP/3, link prefetching, back/forward cache.
**Blocking:** uBlock Origin's lists, page functions, dangerous sites, tracking codes, tracker cookies, fingerprinting.
**New:** tab groups, tabs on top, split view, command palette, reader view, saved sessions, history of restored
tabs, passwords, import, extensions, translation, assistant, settings search, many appearance settings.
**Changed:** Google is the default search engine.
**Fixed:** pages answering with an error status showed AETHER's error page; a crash when a tab closed while its
page was still answering; several rules for one object cancelled each other; scripts for a site came one page late.

## 0.1.0 – 2026-12-28

First version: tabs, workspaces, profiles, private windows, session restore, bookmarks, history, downloads,
AETHER Shield with script control, sleeping tabs, performance page, settings, command line, Arch package.

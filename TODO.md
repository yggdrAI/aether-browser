# To do

## Done
Everything listed under Features in the README, each with tests or a check named in DEVELOPMENT_LOG.md.

## Open
- CI has not run yet; there is no public repository
- Client certificates, printing straight to a printer
- YouTube's waiting time for ad blockers
- Builds for Windows and macOS (untested; secret store, imports and graphics choice are written for Linux)
- Downloads: speed limit, queue
- Memory: 10 to 20 MB more than 0.1.0
- Shield level truly per workspace instead of per site
- Passkey (WebAuthn) dialogs
- Translations; all texts are already marked for it
- Trying screen sharing, camera and notifications by hand on a real desktop
- Light theme on a real desktop; so far checked offscreen only

## Blocked
- AppImage: `linuxdeploy` and `appimagetool` are not installed
- DRM video: needs Widevine, which may not be redistributed
- Full Chrome extensions and picture-in-picture: need support in Qt WebEngine

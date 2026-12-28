# Releasing

Once: `scripts/release.py keygen ~/somewhere-safe/aether.key`. Keep the file offline and make a backup; without it
nobody who has AETHER can be offered another signed update. Its public half goes into builds that check for updates:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DAETHER_UPDATE_URL=https://example.org/aether/release.json -DAETHER_UPDATE_KEY=<public key>
```

Each time:

1. Raise the version in `CMakeLists.txt`, `packaging/cachyos/PKGBUILD` and the metainfo file; write `CHANGELOG.md`.
2. `scripts/compliance.py`, then look at what changed in the notices and `sbom.spdx.json`.
3. Publish what CI built, or build outside your home folder: Arch packages record the folder in `.BUILDINFO`.
   `cd packaging/cachyos && makepkg` builds, tests and packs. Then `scripts/webcheck.py`.
4. `mkdir out`, copy the package there, `scripts/release.py source out`.
5. `scripts/release.py sign --key … --notes "…" out`, then `scripts/release.py verify --public … out`.
6. Upload everything in `out`, `release.json` and its signature last.

A description is good for 120 days; sign again before that, even without a new version. To take a release back,
publish a higher version. AETHER refuses older versions, older descriptions, expired ones, and files that differ.

## Before publishing binaries

- [ ] `scripts/compliance.py --check` finds nothing
- [ ] the source archive lies next to the package (it holds the source of adblock-rust, as the MPL asks)
- [ ] `LICENSE`, `THIRD_PARTY_NOTICES.txt` and `sbom.spdx.json` are in the package
- [ ] Qt is linked at run time, not packed in; otherwise the LGPL asks for more
- [ ] no filter list and no Widevine in the package
- [ ] a person has gone through *Open questions* below

## Open questions for a lawyer or the owner

- Is the name AETHER free? See [TRADEMARKS.md](../TRADEMARKS.md).
- Who is behind “AETHER contributors”? The notices should name the actual holder.
- H.264 and AAC come from the system's Qt WebEngine. Shipping an engine of one's own would raise patent questions.
- `scriptlets.js` follows uBlock Origin's documented names and arguments. It was written anew, but has not been compared by anyone independent.
- Rules on browsers and encryption exports differ by country and have not been looked at.
- `flatbuffers` and `seahash` ship without licence text; the notices add the standard one.

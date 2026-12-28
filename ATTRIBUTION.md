# Attribution

AETHER stands on the work of others. Licence texts are in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt),
every package is listed in [sbom.spdx.json](sbom.spdx.json); both come from `scripts/compliance.py`.

| Part | Used for | Licence | How |
|---|---|---|---|
| Qt 6, Qt WebEngine | interface, engine | LGPL-3.0 | installed on the system, linked at run time |
| Chromium, inside Qt WebEngine | showing pages | BSD-3-Clause and others, see `chrome://credits` | as above |
| adblock-rust by Brave | matching filter rules | MPL-2.0 | unmodified crate, linked in |
| 45 further Rust crates | needed by adblock-rust | MIT, Apache-2.0, Unicode-3.0, Unlicense | unmodified, linked in |
| Mozilla Readability | reader view | Apache-2.0 | unmodified file in `third_party/readability` |
| Lucide | icons | ISC | files in `resources/icons` |
| libsecret, OpenSSL, SQLite | passwords, signatures, data | LGPL-2.1+, Apache-2.0, public domain | system libraries |

**Filter lists** are not part of AETHER. The browser fetches them from their authors: EasyList, EasyPrivacy and
Fanboy's lists (GPL-3.0 or CC-BY-SA-3.0), uBlock Origin's lists (GPL-3.0), AdGuard's (GPL-3.0). Do not add copies to
a package without meeting those terms.

**Written for AETHER:** `filtering/rust-engine/src/scriptlets.js` answers to the names and arguments the
lists use, which uBlock Origin defined. It contains none of its code.

#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
"""Lists the Rust packages for Flatpak, which builds without a network. Checksums come from Cargo.lock."""
import json, tomllib
from pathlib import Path

here = Path(__file__).resolve().parent
lock = tomllib.loads((here.parent.parent / "filtering/rust-engine/Cargo.lock").read_text())
out = []
for p in lock["package"]:
    if "source" not in p:
        continue
    assert p["source"].startswith("registry+https://github.com/rust-lang/crates.io-index"), p["name"]
    dest = f"cargo/vendor/{p['name']}-{p['version']}"
    out += [{"type": "archive", "archive-type": "tar-gzip", "sha256": p["checksum"], "dest": dest,
             "url": f"https://static.crates.io/crates/{p['name']}/{p['name']}-{p['version']}.crate"},
            {"type": "inline", "contents": json.dumps({"package": p["checksum"], "files": {}}), "dest": dest, "dest-filename": ".cargo-checksum.json"}]
out.append({"type": "inline", "dest": "cargo", "dest-filename": "config.toml",
            "contents": '[source.crates-io]\nreplace-with = "vendored"\n[source.vendored]\ndirectory = "/run/build/aether/cargo/vendor"\n'})
(here / "cargo-sources.json").write_text(json.dumps(out, indent=1) + "\n")

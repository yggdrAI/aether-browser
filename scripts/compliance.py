#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
"""Keeps track of licences. Needs only Python and Cargo; downloads nothing.

    scripts/compliance.py            writes THIRD_PARTY_NOTICES.txt and sbom.spdx.json
    scripts/compliance.py --check    fails if a file has no licence, a dependency has one that
                                     was not approved, or the two files are out of date
"""
import argparse, fnmatch, hashlib, json, re, subprocess, sys, tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
# What may be linked into an Apache-2.0 program without further thought. Anything
# else has to be looked at by a person before it is added here.
APPROVED = {"MIT", "Apache-2.0", "MPL-2.0", "ISC", "Unicode-3.0", "BSD-2-Clause", "BSD-3-Clause", "Zlib", "Unlicense", "CC0-1.0", "0BSD"}
# Libraries of the system: linked at run time, not part of what AETHER ships.
SYSTEM = [
    ("Qt 6 (base, declarative, svg, wayland)", "LGPL-3.0-only", "https://code.qt.io/cgit/qt/"),
    ("Qt WebEngine, with Chromium", "LGPL-3.0-only", "https://code.qt.io/cgit/qt/qtwebengine.git/"),
    ("libsecret", "LGPL-2.1-or-later", "https://gitlab.gnome.org/GNOME/libsecret"),
    ("OpenSSL (libcrypto)", "Apache-2.0", "https://github.com/openssl/openssl"),
    ("SQLite", "blessing", "https://sqlite.org/src"),
]
BUNDLED = [
    ("Mozilla Readability", "0.6.0", "Apache-2.0", "https://github.com/mozilla/readability", "third_party/readability/LICENSE.md"),
    ("Lucide icons", "0.468.0", "ISC", "https://github.com/lucide-icons/lucide", "resources/LUCIDE-LICENSE"),
]

MIT = """Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE."""


def tracked():
    out = subprocess.run(["git", "ls-files", "-co", "--exclude-standard", "-z"], cwd=ROOT, capture_output=True, check=True).stdout
    return sorted(p for p in out.decode().split("\0") if p and (ROOT / p).is_file())


def crates():
    m = json.loads(subprocess.run(["cargo", "metadata", "--format-version", "1", "--locked"], cwd=ROOT / "filtering/rust-engine",
                                  capture_output=True, check=True).stdout)
    nodes = {n["id"]: n for n in m["resolve"]["nodes"]}
    # What ends up in the program: build scripts and macros run only while building.
    macros = {p["id"] for p in m["packages"] if any("proc-macro" in t["kind"] for t in p["targets"])}
    seen, todo = set(), [m["resolve"]["root"]]
    while todo:
        i = todo.pop()
        if i in seen or i in macros:
            continue
        seen.add(i)
        todo += [d["pkg"] for d in nodes[i]["deps"] if any(k["kind"] is None for k in d["dep_kinds"])]
    for p in sorted(m["packages"], key=lambda p: (p["name"], p["version"])):
        if p["source"]:
            yield p, p["id"] in seen


def names(expression):
    return [n for n in re.split(r"\s+(?:OR|AND)\s+|/|[()]", expression) if n.strip()]


def approved(expression):
    # An OR needs one approved side, an AND all of them.
    text = expression.replace("/", " OR ")
    inner = re.sub(r"[A-Za-z0-9.+-]+", lambda m: {"OR": "or", "AND": "and"}.get(m[0], str(m[0] in APPROVED)), text)
    return bool(eval(inner, {"__builtins__": {}}))  # only True, False, and, or, brackets are left


def licence_of(path, rules):
    if path.startswith("LICENSES/") or path in ("LICENSE", "THIRD_PARTY_NOTICES.txt", "sbom.spdx.json"):
        return "-"
    raw = (ROOT / path).read_bytes()[:2000].decode(errors="ignore")
    if m := re.search(r"SPDX-License-Identifier: *([^\s*]+)", raw):
        return m[1]
    for rule in reversed(rules):
        for pattern in [rule["path"]] if isinstance(rule["path"], str) else rule["path"]:
            if fnmatch.fnmatch(path, pattern):
                return rule["SPDX-License-Identifier"]
    return None


def notices(linked):
    out = ["Third-party software in AETHER", "=" * 30, "",
           "AETHER itself is licensed under the Apache License 2.0 (LICENSE). It contains the",
           "software below, under the licences given. Written by scripts/compliance.py.", "",
           "Used from the system and not contained:", ""]
    out += [f"  {n}: {l}, {u}" for n, l, u in SYSTEM]
    out += ["", "Chromium's own notices are shown at chrome://credits.", ""]
    parts = [(f"{n} {v}", l, u, (ROOT / f).read_text()) for n, v, l, u, f in BUNDLED]
    for p in linked:
        folder = Path(p["manifest_path"]).parent
        texts = [f for f in sorted(folder.iterdir()) if re.match(r"(?i)(licen[cs]e|copying|notice|copyright|unlicense)", f.name) and f.is_file()]
        text = "\n\n".join(f.read_text(errors="replace").strip() for f in texts)
        if not text:
            # Two packages forgot theirs. The licence they name asks for the text all the same.
            who = "Copyright (c) " + (", ".join(re.sub(r"\s*<.*?>", "", a) for a in p["authors"]) or f"the authors of {p['name']}")
            text = who + "\n\n" + (MIT if p["license"] == "MIT" else (ROOT / f"LICENSES/{p['license']}.txt").read_text())
        parts.append((f"{p['name']} {p['version']}", p["license"], p["repository"] or f"https://crates.io/crates/{p['name']}", text))
    shared = {}
    for title, licence, url, text in parts:
        shared.setdefault(text.strip(), []).append(f"{title}\n  Licence: {licence}\n  Source: {url}")
    for text, users in shared.items():
        out += ["-" * 78, *users, "", text, ""]
    return "\n".join(line.rstrip() for line in "\n".join(out).splitlines()) + "\n"


def sbom(all_crates, version):
    ident = lambda s: "SPDXRef-" + re.sub(r"[^A-Za-z0-9.-]", "-", s)
    clean = lambda l: l.replace("/", " OR ")
    lock = {(p["name"], p["version"]): p.get("checksum") for p in tomllib.loads((ROOT / "filtering/rust-engine/Cargo.lock").read_text())["package"]}
    root = ident("aether-browser")
    package = lambda i, n, v, l, u, **more: {"SPDXID": i, "name": n, "versionInfo": v, "downloadLocation": u, "filesAnalyzed": False,
                                              "licenseConcluded": l, "licenseDeclared": l, "copyrightText": "NOASSERTION", **more}
    packages = [package(root, "aether-browser", version, "Apache-2.0", "NOASSERTION")]
    links = [("SPDXRef-DOCUMENT", "DESCRIBES", root)]
    for n, v, l, u, _ in BUNDLED:
        packages.append(package(ident(n), n, v, l, u)); links.append((root, "CONTAINS", ident(n)))
    for n, l, u in SYSTEM:
        packages.append(package(ident(n), n, "NOASSERTION", l, u)); links.append((root, "DYNAMIC_LINK", ident(n)))
    for p, inside in all_crates:
        i = ident(f"crate-{p['name']}-{p['version']}")
        packages.append(package(i, p["name"], p["version"], clean(p["license"]), f"https://crates.io/api/v1/crates/{p['name']}/{p['version']}/download",
                                checksums=[{"algorithm": "SHA256", "checksumValue": lock[p["name"], p["version"]]}],
                                externalRefs=[{"referenceCategory": "PACKAGE-MANAGER", "referenceType": "purl", "referenceLocator": f"pkg:cargo/{p['name']}@{p['version']}"}]))
        links.append((root, "STATIC_LINK", i) if inside else (i, "BUILD_DEPENDENCY_OF", root))
    digest = hashlib.sha256(json.dumps(packages, sort_keys=True).encode()).hexdigest()
    # No time of writing: the same sources give the same file.
    return json.dumps({"spdxVersion": "SPDX-2.3", "dataLicense": "CC0-1.0", "SPDXID": "SPDXRef-DOCUMENT", "name": f"aether-browser-{version}",
                       "documentNamespace": f"urn:sha256:{digest}", "creationInfo": {"created": "2026-01-01T00:00:00Z", "creators": ["Tool: scripts/compliance.py"]},
                       "packages": packages, "relationships": [{"spdxElementId": a, "relationshipType": r, "relatedSpdxElement": b} for a, r, b in links]}, indent=1) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true")
    check = ap.parse_args().check
    problems = []
    rules = tomllib.loads((ROOT / "REUSE.toml").read_text())["annotations"]
    used = set()
    for path in tracked():
        licence = licence_of(path, rules)
        if licence is None:
            problems.append(f"no licence: {path}")
        elif licence != "-":
            used |= set(names(licence))
    texts = {p.stem for p in (ROOT / "LICENSES").glob("*.txt")}
    problems += [f"no text in LICENSES/ for {n}" for n in sorted(used - texts)] + [f"not used: LICENSES/{n}.txt" for n in sorted(texts - used)]
    found = list(crates())
    problems += [f"licence not approved: {p['name']} {p['license']}" for p, _ in found if not p["license"] or not approved(p["license"])]
    version = re.search(r"project\(aether-browser VERSION ([\d.]+)", (ROOT / "CMakeLists.txt").read_text())[1]
    for name, text in (("THIRD_PARTY_NOTICES.txt", notices([p for p, inside in found if inside])), ("sbom.spdx.json", sbom(found, version))):
        if not check:
            (ROOT / name).write_text(text)
        elif not (ROOT / name).exists() or (ROOT / name).read_text() != text:
            problems.append(f"out of date: {name} (run scripts/compliance.py)")
    print(*problems, sep="\n", end="\n" if problems else "")
    print(f"{len(found)} crates, {sum(i for _, i in found)} of them in the program; {len(problems)} problems")
    return bool(problems)


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
"""Makes and signs releases. Uploads nothing.

    scripts/release.py keygen KEY              new Ed25519 key; prints the public half for AETHER_UPDATE_KEY
    scripts/release.py source DIR              source archive, with the sources of all Rust packages
    scripts/release.py sign --key KEY DIR      release.json, release.json.sig and SHA256SUMS for the files in DIR
    scripts/release.py verify --public B64 DIR checks all of them again

Keep the key away from the repository and the server. Whoever has it can offer updates.
"""
import argparse, base64, datetime, hashlib, json, os, re, subprocess, sys, tarfile, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VERSION = re.search(r"project\(aether-browser VERSION ([\d.]+)", (ROOT / "CMakeLists.txt").read_text())[1]
OWN = ("release.json", "release.json.sig", "SHA256SUMS")


def openssl(*args, **more):
    return subprocess.run(["openssl", *map(str, args)], check=True, capture_output=True, **more).stdout


def public(key):
    return base64.b64encode(openssl("pkey", "-in", key, "-pubout", "-outform", "DER")[-32:]).decode()


def digest(path):
    with open(path, "rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def keygen(a):
    path = Path(a.path).resolve()
    if path.exists():
        sys.exit(f"{path} is there already")
    if path.is_relative_to(ROOT):
        sys.exit("Not inside the repository, please.")
    os.umask(0o077)
    openssl("genpkey", "-algorithm", "ED25519", "-out", path)
    print(public(path))


def source(a):
    out = Path(a.path); out.mkdir(parents=True, exist_ok=True)
    name = f"aether-browser-{VERSION}"
    files = subprocess.run(["git", "ls-files", "-co", "--exclude-standard", "-z"], cwd=ROOT, capture_output=True, check=True).stdout.decode().split("\0")
    when = int(os.environ.get("SOURCE_DATE_EPOCH", 1767225600))

    def plain(i):  # the same sources give the same archive
        i.uid = i.gid = 0; i.uname = i.gname = ""; i.mtime = when; i.mode = 0o755 if i.mode & 0o100 else 0o644
        return i
    with tempfile.TemporaryDirectory() as t:
        config = subprocess.run(["cargo", "vendor", "--locked", f"{t}/vendor"], cwd=ROOT / "filtering/rust-engine", check=True, capture_output=True, text=True).stdout
        Path(t, "config.toml").write_text(config.replace(f"{t}/vendor", "vendor"))
        entries = [(ROOT / f, f) for f in files if f and (ROOT / f).is_file()]
        entries += [(p, f"filtering/rust-engine/{p.relative_to(t)}") for p in Path(t, "vendor").rglob("*") if p.is_file()]
        entries.append((Path(t, "config.toml"), "filtering/rust-engine/.cargo/config.toml"))
        target = out / f"{name}.tar.xz"
        with tarfile.open(target, "w:xz", preset=6) as tar:
            for path, inside in sorted(entries, key=lambda e: e[1]):
                tar.add(path, f"{name}/{inside}", recursive=False, filter=plain)
    print(target)


def platform(name):
    if name.endswith(".pkg.tar.zst"):
        return "linux-x86_64-arch"
    return "source" if name.endswith(".tar.xz") else None


def sign(a):
    folder = Path(a.path)
    files = [f for f in sorted(folder.iterdir()) if f.is_file() and f.name not in OWN]
    now = datetime.datetime.now(datetime.timezone.utc).replace(microsecond=0)
    stamp = lambda t: t.isoformat().replace("+00:00", "Z")
    listed = [{"platform": platform(f.name), "name": f.name, "sha256": digest(f), "size": f.stat().st_size} for f in files if platform(f.name)]
    if not any(f["platform"] == "source" for f in listed) and not a.no_source:
        sys.exit("The source archive is missing (scripts/release.py source DIR).")
    manifest = folder / "release.json"
    manifest.write_text(json.dumps({"product": "aether-browser", "version": a.version or VERSION, "released": stamp(now),
                                    "expires": stamp(now + datetime.timedelta(days=a.days)), "notes": a.notes, "files": listed}, indent=1) + "\n")
    signature = openssl("pkeyutl", "-sign", "-rawin", "-inkey", a.key, "-in", manifest)
    (folder / "release.json.sig").write_text(base64.b64encode(signature).decode() + "\n")
    (folder / "SHA256SUMS").write_text("".join(f"{digest(f)}  {f.name}\n" for f in [*files, manifest]))
    print(f"signed {len(listed)} files, public key {public(a.key)}")


def verify(a):
    folder = Path(a.path)
    with tempfile.TemporaryDirectory() as t:
        Path(t, "key").write_bytes(bytes.fromhex("302a300506032b6570032100") + base64.b64decode(a.public))
        Path(t, "sig").write_bytes(base64.b64decode((folder / "release.json.sig").read_text()))
        try:
            openssl("pkeyutl", "-verify", "-rawin", "-pubin", "-keyform", "DER", "-inkey", f"{t}/key", "-sigfile", f"{t}/sig", "-in", folder / "release.json")
        except subprocess.CalledProcessError:
            sys.exit("The signature does not match.")
    for f in json.loads((folder / "release.json").read_text())["files"]:
        if digest(folder / f["name"]) != f["sha256"]:
            sys.exit(f"{f['name']} was changed.")
    print("good")


ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
sub = ap.add_subparsers(required=True)
for run in (keygen, source, sign, verify):
    p = sub.add_parser(run.__name__); p.add_argument("path"); p.set_defaults(run=run)
    if run is sign:
        p.add_argument("--key", required=True); p.add_argument("--notes", default=""); p.add_argument("--days", type=int, default=120)
        p.add_argument("--version"); p.add_argument("--no-source", action="store_true")
    if run is verify:
        p.add_argument("--public", required=True)
a = ap.parse_args()
a.run(a)

#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
"""Loads real websites and prints what the pages themselves measured.

Each site is loaded cold (new profile, empty cache) and warm. Results depend on
the network, so compare versions in one call: rounds alternate between them.

    scripts/pageload.py --browser old=/path/aether --browser new=build/app/aether URL...
"""
import argparse, json, os, re, shutil, sqlite3, statistics, subprocess, sys, tempfile, threading, time
from pathlib import Path


def load(binary, home, url, limit):
    env = {k: v for k, v in os.environ.items() if not k.startswith("XDG_") or k == "XDG_RUNTIME_DIR"}
    env.update(HOME=str(home), AETHER_TRACE="1")
    began = time.time()
    p = subprocess.Popen([binary, url], env=env, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    timer = threading.Timer(limit, p.kill)
    timer.start()
    found = None
    for line in p.stdout:
        if m := re.match(r"AETHER_PAGE \S+ (\{.*\})", line):
            found = json.loads(m[1])
            break
    timer.cancel()
    if found:
        found["wall"] = (time.time() - began) * 1000
    p.terminate()
    try:
        p.wait(5)
    except subprocess.TimeoutExpired:
        p.kill()
    return found


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--browser", action="append", required=True, help="name=path")
    ap.add_argument("--rounds", type=int, default=1)
    ap.add_argument("--limit", type=int, default=30, help="seconds until a load counts as failed")
    ap.add_argument("--lists", help="directory with downloaded filter lists")
    ap.add_argument("--json")
    ap.add_argument("urls", nargs="+")
    a = ap.parse_args()
    results = {}
    for _ in range(a.rounds):
        for url in a.urls:
            for spec in a.browser:
                name, binary = spec.split("=", 1)
                home = Path(tempfile.mkdtemp(prefix="aether-load-"))
                try:
                    if a.lists:
                        shutil.copytree(a.lists, home / ".local/share/aether/filters")
                    for kind in ("cold", "warm"):
                        r = load(binary, home, url, a.limit)
                        results.setdefault((name, kind), []).append((url, r))
                        d = r or {}
                        print(f"{name:6} {kind} {url[8:38]:30} " + (" ".join(f"{k} {d[k] or 0:.0f}" if isinstance(d.get(k), (int, float)) else f"{k} {d.get(k)}" for k in ("dns", "connect", "ttfb", "fcp", "load", "worstDns", "requests", "protocol")) if r else f"FAILED after {a.limit} s"), flush=True)
                finally:
                    shutil.rmtree(home, ignore_errors=True)
    print()
    for (name, kind), rows in results.items():
        good = [r for _, r in rows if r]
        if good:
            m = lambda k: statistics.median(r[k] or 0 for r in good)
            print(f"{name:6} {kind}: median first paint {m('fcp'):.0f} ms, loaded {m('load'):.0f} ms, DNS {m('dns'):.0f} ms, failed {len(rows) - len(good)}/{len(rows)}")
    if a.json:
        Path(a.json).write_text(json.dumps([{"browser": n, "kind": k, "runs": v} for (n, k), v in results.items()], indent=1))


main()

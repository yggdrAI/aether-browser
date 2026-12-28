#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
"""Measures the real browser on this computer. Nothing is estimated.

Uses a throwaway profile and pages served from this computer, so your data is
not touched and the internet connection does not matter. Windows open on the
current display. Takes about a minute.

    scripts/benchmark.py [--browser build/app/aether] [--runs 5] [--tabs 10] [--json out.json]
"""
import argparse, functools, http.server, json, os, re, shutil, signal, sqlite3, statistics
import subprocess, sys, tempfile, threading, time
from pathlib import Path

PAGE = "<!doctype html><title>Page {n}</title><h1>Page {n}</h1>" + "".join(
    f"<p id=p{i}>Paragraph {i} with a few words of text to lay out.</p>" for i in range(400)
) + "<script>const a=[];for(let i=0;i<2e4;i++)a.push({{i,s:'x'+i}});window.a=a</script>"


class Pages(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        body = PAGE.format(n=self.path.strip("/")).encode()
        self.send_response(200)
        self.send_header("Content-Type", "text/html")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *_):
        pass


def tree(pid):
    kids = {}
    for p in Path("/proc").glob("[0-9]*/stat"):
        try:
            text = p.read_text()
        except OSError:
            continue
        kids.setdefault(int(text.rsplit(")", 1)[1].split()[1]), []).append(int(p.parent.name))
    found, todo = [], [pid]
    while todo:
        p = todo.pop()
        found.append(p)
        todo += kids.get(p, [])
    return found


def memory_mb(pid):
    """Proportional share: memory used by several processes counts once."""
    total, hidden = 0, 0
    for p in tree(pid):
        try:
            total += int(re.search(r"^Pss:\s+(\d+)", Path(f"/proc/{p}/smaps_rollup").read_text(), re.M)[1])
        except (OSError, TypeError):
            try:  # sandboxed pages hide their share; resident minus shared is a lower bound
                size = Path(f"/proc/{p}/statm").read_text().split()
                total += (int(size[1]) - int(size[2])) * os.sysconf("SC_PAGE_SIZE") // 1024
                hidden += 1
            except OSError:
                pass
    return round(total / 1024), hidden


def cpu_seconds(pid):
    ticks = 0
    for p in tree(pid):
        try:
            f = Path(f"/proc/{p}/stat").read_text().rsplit(")", 1)[1].split()
            ticks += int(f[11]) + int(f[12])
        except OSError:
            pass
    return ticks / os.sysconf("SC_CLK_TCK")


class Browser:
    def __init__(self, binary, home, *urls):
        env = {k: v for k, v in os.environ.items() if not k.startswith("XDG_") or k == "XDG_RUNTIME_DIR"}
        env.update(HOME=str(home), AETHER_TRACE="1")
        self.process = subprocess.Popen([binary, *urls], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self.marks = {}
        threading.Thread(target=self.read, daemon=True).start()

    def read(self):
        for line in self.process.stdout:
            if m := re.match(r"AETHER_TRACE (\S+) (\d+)", line):
                self.marks[m[1]] = int(m[2])

    def wait(self, mark, seconds=20):
        end = time.time() + seconds
        while mark not in self.marks:
            if time.time() > end or self.process.poll() is not None:
                sys.exit(f"The browser did not reach “{mark}”.")
            time.sleep(0.01)
        return self.marks[mark]

    def close(self):
        self.process.send_signal(signal.SIGTERM)
        try:
            self.process.wait(5)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()


def main():
    root = Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--browser", default=str(root / "build/app/aether"))
    ap.add_argument("--runs", type=int, default=5)
    ap.add_argument("--tabs", type=int, default=10)
    ap.add_argument("--lists", help="directory with downloaded filter lists to use")
    ap.add_argument("--json")
    a = ap.parse_args()

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Pages)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    url = lambda n: f"http://127.0.0.1:{server.server_port}/{n}"
    home = Path(tempfile.mkdtemp(prefix="aether-benchmark-"))
    data = home / ".local/share/aether"
    out = {}
    try:
        if a.lists:
            shutil.copytree(a.lists, data / "filters")
        first = Browser(a.browser, home, url(0))  # creates the profile
        first.wait("first-page-loaded")
        time.sleep(1)
        first.close()
        db = sqlite3.connect(data / "aether.sqlite")
        db.execute("INSERT OR REPLACE INTO settings(key, value) VALUES('autoUpdateLists', '[false]')")
        db.commit()
        db.close()

        starts = []
        for _ in range(a.runs):
            b = Browser(a.browser, home)
            b.wait("first-page-loaded")
            starts.append(b.marks.copy())
            time.sleep(0.4)
            b.close()
        for key in ("core-ready", "window-shown", "first-page-loaded"):
            values = [s[key] for s in starts]
            out[f"start: {key} (ms)"] = {"median": statistics.median(values), "min": min(values), "max": max(values)}

        b = Browser(a.browser, home)
        b.wait("first-page-loaded")
        time.sleep(4)
        out["memory, 1 tab (MB)"], hidden = memory_mb(b.process.pid)
        for n in range(1, a.tabs):
            subprocess.run([a.browser, url(n)], env={**os.environ, "HOME": str(home), **{k: "" for k in os.environ if k.startswith("XDG_") and k != "XDG_RUNTIME_DIR"}}, check=True)
            time.sleep(0.25)
        time.sleep(4)
        out[f"memory, {a.tabs} loaded tabs (MB)"], hidden = memory_mb(b.process.pid)
        before = cpu_seconds(b.process.pid)
        time.sleep(10)
        out[f"idle, {a.tabs} loaded tabs (% of one core)"] = round((cpu_seconds(b.process.pid) - before) * 10, 2)
        b.close()

        b = Browser(a.browser, home)
        out[f"restore {a.tabs} tabs, current one loaded (ms)"] = b.wait("first-page-loaded")
        time.sleep(4)
        out[f"memory, {a.tabs} restored tabs, 1 loaded (MB)"], hidden = memory_mb(b.process.pid)
        b.close()
        if hidden:
            out["note"] = f"{hidden} processes hide their proportional share; for them private memory was counted (a lower bound)"
    finally:
        server.shutdown()
        shutil.rmtree(home, ignore_errors=True)

    for k, v in out.items():
        print(f"{k:46} {v if not isinstance(v, dict) else '{median}   (min {min}, max {max})'.format(**v)}")
    if a.json:
        Path(a.json).write_text(json.dumps(out, indent=2) + "\n")


main()

#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AETHER contributors
# SPDX-License-Identifier: Apache-2.0
"""Checks the finished browser against the real web, with a throwaway profile.

Reads the sandbox from the kernel, tries broken certificates and loads sites that need a lot
of JavaScript. Needs the internet; takes about a minute. Fails if a protection is missing.

    scripts/webcheck.py [--browser build/app/aether] [--json out.json]
"""
import argparse, base64, json, os, shutil, signal, socket, struct, subprocess, sys, tempfile, time, urllib.request
from pathlib import Path

SITES = ["https://github.com/torvalds/linux", "https://www.openstreetmap.org/", "https://excalidraw.com/", "https://www.reddit.com/",
         "https://developer.mozilla.org/en-US/docs/Web/JavaScript", "https://react.dev/", "https://www.google.com/search?q=otter",
         "https://en.wikipedia.org/wiki/Otter", "https://www.bbc.com/"]
BROKEN = ["https://expired.badssl.com/", "https://wrong.host.badssl.com/", "https://self-signed.badssl.com/", "https://untrusted-root.badssl.com/"]

GOOD = "https://sha256.badssl.com/"


class Page:
    """A DevTools connection to one page."""
    def __init__(self, port, target):
        self.link = socket.create_connection(("127.0.0.1", port), timeout=20)
        path = target["webSocketDebuggerUrl"].split(str(port), 1)[1]
        self.link.sendall(f"GET {path} HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: {base64.b64encode(os.urandom(16)).decode()}\r\nSec-WebSocket-Version: 13\r\n\r\n".encode())
        self.file, self.count, self.errors = self.link.makefile("rb"), 0, []
        while self.file.readline() != b"\r\n":
            pass

    def frame(self):
        data = b""
        while True:
            first, length = self.file.read(2)
            if length == 126:
                length = struct.unpack(">H", self.file.read(2))[0]
            elif length == 127:
                length = struct.unpack(">Q", self.file.read(8))[0]
            data += self.file.read(length)
            if first & 0x80:
                return json.loads(data)

    def call(self, method, **params):
        self.count += 1
        text = json.dumps({"id": self.count, "method": method, "params": params}).encode()
        mask, n = os.urandom(4), len(text)
        head = bytes([0x80 | n]) if n < 126 else b"\xfe" + struct.pack(">H", n) if n < 65536 else b"\xff" + struct.pack(">Q", n)
        self.link.sendall(b"\x81" + head + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(text)))
        while (answer := self.frame()).get("id") != self.count:
            if answer.get("method") == "Runtime.exceptionThrown":
                self.errors.append(answer["params"]["exceptionDetails"].get("exception", {}).get("description", "?")[:200])
        return answer.get("result", {})

    def js(self, code):
        return self.call("Runtime.evaluate", expression=code, returnByValue=True, awaitPromise=True).get("result", {}).get("value")


def family(pid):
    found = [pid]
    for p in found:
        for t in Path(f"/proc/{p}/task").glob("*/children"):
            found += map(int, t.read_text().split())
    return found


def status(pid, key):
    return next((l.split()[1] for l in Path(f"/proc/{pid}/status").read_text().splitlines() if l.startswith(key + ":")), "?")


def renderers(pid):
    out = []
    for p in family(pid):
        try:
            if "--type=renderer" in Path(f"/proc/{p}/cmdline").read_bytes().replace(b"\0", b" ").decode():
                # A sandboxed process sits in name spaces of its own, which others may not even look at.
                try:
                    own = os.readlink(f"/proc/{p}/ns/pid") != os.readlink(f"/proc/{pid}/ns/pid")
                except PermissionError:
                    own = True
                out.append({"seccomp": status(p, "Seccomp") == "2", "no new privileges": status(p, "NoNewPrivs") == "1", "own name space": own})
        except OSError:
            pass
    return out


def main():
    root = Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--browser", default=str(root / "build/app/aether"))
    ap.add_argument("--json")
    a = ap.parse_args()
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0)); port = s.getsockname()[1]
    home = Path(tempfile.mkdtemp(prefix="aether-webcheck-"))
    env = {k: v for k, v in os.environ.items() if not k.startswith("XDG_") or k == "XDG_RUNTIME_DIR"}
    env.update(HOME=str(home), QTWEBENGINE_REMOTE_DEBUGGING=f"127.0.0.1:{port}")
    env.setdefault("QT_QPA_PLATFORM", "offscreen")
    if env["QT_QPA_PLATFORM"] != "offscreen" and not os.environ.get("AETHER_TEST_ON_SCREEN"):
        env["QT_QPA_PLATFORM"] = "offscreen"
    p = subprocess.Popen([a.browser, "https://example.com/", "https://example.org/"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    failed, out = [], {"sites": {}, "certificates": {}}

    def expect(what, good):
        print(("ok      " if good else "FAILED  ") + what, flush=True)
        if not good:
            failed.append(what)
    targets = lambda: [t for t in json.load(urllib.request.urlopen(f"http://127.0.0.1:{port}/json", timeout=5)) if t["type"] == "page"]
    try:
        for _ in range(40):
            time.sleep(0.5)
            try:
                if sum("example." in t["url"] for t in targets()) == 2:
                    break
            except OSError:
                pass
        time.sleep(1.5)
        out["renderers"] = found = renderers(p.pid)
        expect(f"{len(found)} page processes, two sites kept apart", len(found) >= 2)
        for key in ("seccomp", "no new privileges", "own name space"):
            expect(f"sandbox: {key}", bool(found) and all(r[key] for r in found))
        # Opened in new tabs: a page with a broken certificate waits for the user and never answers.
        for url in [*BROKEN, GOOD]:
            subprocess.run([a.browser, url], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=10)
        time.sleep(6)
        titles = {t["url"]: t["title"] for t in targets()}
        for url in [*BROKEN, GOOD]:
            # Pages of badssl.com carry the host as their title.
            opened = titles.get(url, "") == url[8:-1]
            out["certificates"][url] = not opened
            expect(("opened: " if url == GOOD else "refused: ") + url, opened == (url == GOOD))
        # The tab in front: others are not painted.
        page = Page(port, next(t for t in targets() if t["url"] == GOOD))
        page.call("Runtime.enable")
        for url in SITES:
            page.errors.clear()
            page.call("Page.navigate", url=url)
            time.sleep(4)
            got = page.js("""new Promise(done=>{const n=performance.getEntriesByType('navigation')[0];let l=0;new PerformanceObserver(x=>{for(const e of x.getEntries())l=e.startTime}).observe({type:'largest-contentful-paint',buffered:true});
                setTimeout(()=>done({title:document.title.slice(0,40),text:document.body.innerText.length,elements:document.querySelectorAll('*').length,fcp:Math.round(performance.getEntriesByName('first-contentful-paint')[0]?.startTime??0),
                lcp:Math.round(l),load:Math.round(n?.loadEventEnd??0),protocol:n?.nextHopProtocol}),100)})""") or {}
            out["sites"][url] = {**got, "errors": page.errors[:3]}
            expect(f"{url[8:44]:36} {got.get('elements', 0):6} elements, first paint {got.get('fcp')}, largest {got.get('lcp')}, load {got.get('load')} ms, {got.get('protocol')}, {len(page.errors)} script errors", got.get("elements", 0) > 60)
    finally:
        p.send_signal(signal.SIGTERM)
        try:
            p.wait(8)
        except subprocess.TimeoutExpired:
            p.kill()
        shutil.rmtree(home, ignore_errors=True)
    if a.json:
        Path(a.json).write_text(json.dumps(out, indent=1) + "\n")
    return bool(failed)


if __name__ == "__main__":
    sys.exit(main())

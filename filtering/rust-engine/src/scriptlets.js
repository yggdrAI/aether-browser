// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

// Functions that filter lists may call with "+js(name, arguments)". Written for
// AETHER after uBlock Origin's public documentation of their names and arguments.
// Lists choose among them and pass values; they cannot bring code of their own.
//
// Each section starts with "/// name alias... [trusted]". Trusted ones change what
// a page receives and work only for uBlock's own lists and the user's rules.

/// aether-lib
function aetherLib() {
    if (aetherLib.it) return aetherLib.it;
    const lib = aetherLib.it = {};
    const same = (wrapper, original) => { try { wrapper.toString = Function.prototype.toString.bind(original); } catch { } return wrapper; };
    lib.wrap = (owner, name, make) => {
        const original = owner[name];
        if (typeof original === "function") owner[name] = same(make(original), original);
    };
    lib.regex = text => {
        if (!text || text === "*") return /^/;
        const m = /^\/(.+)\/([a-z]*)$/s.exec(text);
        try { if (m) return new RegExp(m[1], m[2].replace("v", "u")); } catch { return /$^/; }
        return new RegExp(text.replace(/[.*+?^${}()|[\]\\]/g, "\\$&"));
    };
    // A leading "!" turns the condition around.
    lib.matcher = text => {
        const not = typeof text === "string" && text.length > 1 && text[0] === "!";
        const re = lib.regex(not ? text.slice(1) : text);
        return value => { re.lastIndex = 0; return re.test(String(value)) !== not; };
    };
    lib.constant = value => {
        const known = { "undefined": undefined, "false": false, "true": true, "null": null, "''": "", "": "", "[]": [], "{}": {},
            noopFunc: () => { }, trueFunc: () => true, falseFunc: () => false, throwFunc: () => { throw new Error(); },
            noopCallbackFunc: () => () => { }, noopPromiseResolve: () => Promise.resolve(new Response()), noopPromiseReject: () => Promise.reject(),
            emptyArr: [], emptyObj: {}, yes: "yes", no: "no", on: "on", off: "off", accept: "accept", reject: "reject", allow: "allow", deny: "deny" };
        if (Object.hasOwn(known, value)) return { value: known[value] };
        if (/^-?\d+(\.\d+)?$/.test(value) && Math.abs(Number(value)) <= 0x7fff) return { value: Number(value) };
        return null;
    };
    // Calls "found" with the object and the last name of a chain like "a.b.c",
    // at once or as soon as the page creates the missing part.
    lib.follow = (root, chain, found) => {
        const parts = chain.split(".");
        const step = (owner, i) => {
            const name = parts[i];
            if (i === parts.length - 1) return found(owner, name);
            let value = owner[name];
            if (value !== null && (typeof value === "object" || typeof value === "function")) return step(value, i + 1);
            const had = Object.getOwnPropertyDescriptor(owner, name);
            if (had && !had.configurable) return;
            // Several rules may wait for the same object, so each passes on to the one before.
            Object.defineProperty(owner, name, { configurable: true, enumerable: true, get: () => had?.get ? had.get.call(owner) : value,
                set: v => { if (had?.set) had.set.call(owner, v); else value = v; if (v !== null && (typeof v === "object" || typeof v === "function")) try { step(v, i + 1); } catch { } } });
        };
        step(root, 0);
    };
    lib.stop = () => {
        const token = "aether-" + Math.random().toString(36).slice(2);
        addEventListener("error", e => { if (String(e.message).includes(token)) { e.preventDefault(); e.stopImmediatePropagation(); } }, true);
        return () => { throw new ReferenceError(token); };
    };
    // ---- data ----
    const visit = (o, path, act) => {
        if (o === null || typeof o !== "object") return false;
        const [head, ...rest] = path;
        if (head === "[]" || head === "{}" || head === "*") {
            let hit = false;
            for (const k of Object.keys(o)) hit = (rest.length ? visit(o[k], rest, act) : act(o, k)) || hit;
            return hit;
        }
        if (head === "[-]") {
            if (!Array.isArray(o)) return false;
            let hit = false;
            for (let i = o.length - 1; i >= 0; --i) if (visit(o[i], rest, () => true)) { o.splice(i, 1); hit = true; }
            return hit;
        }
        if (!Object.hasOwn(o, head)) return false;
        return rest.length ? visit(o[head], rest, act) : act(o, head);
    };
    lib.pruner = (remove, needles) => {
        const paths = s => (s || "").split(/\s+/).filter(Boolean).map(p => p.split("."));
        const gone = paths(remove), need = paths(needles);
        return o => {
            if (o === null || typeof o !== "object" || !need.every(p => visit(o, p, () => true))) return false;
            let hit = false;
            for (const p of gone) hit = visit(o, p, (owner, k) => delete owner[k]) || hit;
            return hit;
        };
    };
    // ---- network ----
    // "text", "/regex/" or "url:x method:POST"
    lib.request = text => {
        const tests = [];
        const parts = (text || "").match(/(?:[a-z]+:)?\/(?:\\.|[^\\/])+\/[a-z]*(?=\s|$)|\S+/g) || [];
        for (const p of parts) {
            const m = /^(url|method|mode|credentials|body|type):(.+)$/s.exec(p);
            tests.push([m ? m[1] : "url", lib.matcher(m ? m[2] : p)]);
        }
        return d => tests.every(([k, ok]) => ok(d[k] ?? ""));
    };
    const fetchHooks = [], xhrHooks = [];
    lib.onFetch = hook => {
        if (fetchHooks.push(hook) > 1) return;
        lib.wrap(window, "fetch", original => function fetch(...args) {
            const r = args[0] instanceof Request ? args[0] : null, o = args[1] || {};
            const details = { url: r ? r.url : String(args[0]), method: o.method || (r ? r.method : "GET"), mode: o.mode || (r ? r.mode : ""), body: typeof o.body === "string" ? o.body : "" };
            const mine = fetchHooks.filter(h => h.test(details));
            if (mine.some(h => h.block)) return Promise.resolve(new Response("", { status: 200, statusText: "OK" }));
            const promise = Reflect.apply(original, this, args);
            const edits = mine.filter(h => h.edit);
            if (!edits.length) return promise;
            return promise.then(async before => {
                try {
                    const text = await before.clone().text();
                    const after = edits.reduce((t, h) => h.edit(t), text);
                    if (after === text) return before;
                    const out = new Response(after, { status: before.status, statusText: before.statusText, headers: before.headers });
                    for (const k of ["url", "type", "redirected"]) Object.defineProperty(out, k, { value: before[k] });
                    return out;
                } catch { return before; }
            });
        });
    };
    lib.onXhr = hook => {
        if (xhrHooks.push(hook) > 1) return;
        const calls = new WeakMap(), P = XMLHttpRequest.prototype;
        lib.wrap(P, "open", original => function open(method, url, ...rest) {
            const details = { method, url: String(url) }, mine = xhrHooks.filter(h => h.test(details));
            if (mine.length) calls.set(this, { mine, url: details.url }); else calls.delete(this);
            return Reflect.apply(original, this, [method, url, ...rest]);
        });
        lib.wrap(P, "send", original => function send(...args) {
            const call = calls.get(this);
            if (!call?.mine.some(h => h.block)) return Reflect.apply(original, this, args);
            const json = this.responseType === "json", fake = { readyState: 4, status: 200, statusText: "OK", responseURL: call.url, response: json ? {} : "" };
            if (this.responseType === "" || this.responseType === "text") fake.responseText = "";
            for (const k in fake) Object.defineProperty(this, k, { value: fake[k], configurable: true });
            setTimeout(() => { for (const t of ["readystatechange", "load", "loadend"]) this.dispatchEvent(new Event(t)); }, 1);
        });
        for (const name of ["response", "responseText"]) {
            const d = Object.getOwnPropertyDescriptor(P, name);
            Object.defineProperty(P, name, { ...d, get() {
                const value = d.get.call(this), call = calls.get(this);
                if (!call || this.readyState !== 4) return value;
                if (call.from === value && call.name === name) return call.to;
                const json = value !== null && typeof value === "object" && this.responseType === "json";
                if (typeof value !== "string" && !json) return value;
                let to = value;
                try {
                    const text = json ? JSON.stringify(value) : value, after = call.mine.filter(h => h.edit).reduce((t, h) => h.edit(t), text);
                    if (after !== text) to = json ? JSON.parse(after) : after;
                } catch { }
                Object.assign(call, { from: value, to, name });
                return to;
            } });
        }
    };
    lib.jsonEdit = prune => text => {
        try { const o = lib.parse(text); return prune(o) ? JSON.stringify(o) : text; } catch { return text; }
    };
    lib.parse = JSON.parse;
    lib.whenChanged = run => {
        const go = () => { try { run(); } catch { } };
        const start = () => {
            go();
            let waiting = false;
            new MutationObserver(() => { if (!waiting) { waiting = true; requestAnimationFrame(() => { waiting = false; go(); }); } })
                .observe(document.documentElement, { childList: true, subtree: true, attributes: true, attributeFilter: ["class", "style"] });
        };
        document.readyState === "loading" ? addEventListener("DOMContentLoaded", start, { once: true }) : start();
    };
    return lib;
}

/// set-constant set
function setConstant(chain, raw) {
    const lib = aetherLib(), c = lib.constant(raw);
    if (!c || !chain) return;
    lib.follow(window, chain, (owner, name) => {
        const d = Object.getOwnPropertyDescriptor(owner, name);
        if (d && !d.configurable) { if (d.writable) owner[name] = c.value; return; }
        // A value of another kind means the page uses the name for something else.
        const now = owner[name];
        if (now !== undefined && now !== null && c.value !== undefined && c.value !== null && typeof now !== typeof c.value) return;
        Object.defineProperty(owner, name, { configurable: false, enumerable: d ? d.enumerable : true, get: () => c.value, set() { } });
    });
}

/// abort-on-property-read aopr
function abortOnPropertyRead(chain) {
    const lib = aetherLib(), stop = lib.stop();
    lib.follow(window, chain, (owner, name) => {
        const d = Object.getOwnPropertyDescriptor(owner, name);
        if (!d || d.configurable) Object.defineProperty(owner, name, { configurable: false, get: stop, set() { } });
    });
}

/// abort-on-property-write aopw
function abortOnPropertyWrite(chain) {
    const lib = aetherLib(), stop = lib.stop();
    lib.follow(window, chain, (owner, name) => { delete owner[name]; Object.defineProperty(owner, name, { set: stop }); });
}

/// abort-current-script acs abort-current-inline-script acis
function abortCurrentScript(chain, needle, context) {
    const lib = aetherLib(), stop = lib.stop(), text = lib.matcher(needle), source = lib.matcher(context);
    const check = () => {
        const s = document.currentScript;
        if (s instanceof HTMLScriptElement && (!context || source(s.src)) && text(s.src ? "" : s.textContent)) stop();
    };
    lib.follow(window, chain, (owner, name) => {
        const d = Object.getOwnPropertyDescriptor(owner, name);
        if (d && !d.configurable) return;
        let value = owner[name];
        Object.defineProperty(owner, name, { configurable: true, get() { check(); return d?.get ? d.get.call(this) : value; }, set(v) { check(); d?.set ? d.set.call(this, v) : value = v; } });
    });
}

/// addEventListener-defuser aeld prevent-addEventListener
function preventListener(type, needle) {
    const lib = aetherLib(), t = lib.matcher(type), n = lib.matcher(needle);
    lib.wrap(EventTarget.prototype, "addEventListener", original => function addEventListener(...a) {
        let code = "";
        try { code = String(typeof a[1] === "function" ? a[1] : a[1]?.handleEvent); } catch { }
        if ((type || needle) && t(a[0]) && n(code)) return;
        return Reflect.apply(original, this, a);
    });
}

/// aether-timer
function aetherTimer(name, needle, delay, change) {
    const lib = aetherLib(), n = lib.matcher(needle), not = delay?.[0] === "!", ms = delay && delay !== "*" ? parseInt(not ? delay.slice(1) : delay, 10) : NaN;
    lib.wrap(window, name, original => function (...a) {
        const wait = Number(a[1]) || 0;
        if ((needle || delay) && n(typeof a[0] === "function" ? Function.prototype.toString.call(a[0]) : a[0]) && (isNaN(ms) || (wait === ms) !== not)) change(a, wait);
        return Reflect.apply(original, this, a);
    });
}

/// no-setTimeout-if nostif prevent-setTimeout setTimeout-defuser
function preventTimeout(needle, delay) { aetherTimer("setTimeout", needle, delay, a => { a[0] = () => { }; }); }

/// no-setInterval-if nosiif prevent-setInterval setInterval-defuser
function preventInterval(needle, delay) { aetherTimer("setInterval", needle, delay, a => { a[0] = () => { }; }); }

/// adjust-setTimeout nano-setTimeout-booster nano-stb
function adjustTimeout(needle, delay, boost) {
    const b = Math.min(50, Math.max(0.001, parseFloat(boost) || 0.05));
    aetherTimer("setTimeout", needle || "*", delay || "1000", (a, wait) => { a[1] = wait * b; });
}

/// adjust-setInterval nano-setInterval-booster nano-sib
function adjustInterval(needle, delay, boost) {
    const b = Math.min(50, Math.max(0.001, parseFloat(boost) || 0.05));
    aetherTimer("setInterval", needle || "*", delay || "1000", (a, wait) => { a[1] = wait * b; });
}

/// no-fetch-if prevent-fetch
function preventFetch(what) { const lib = aetherLib(); if (what) lib.onFetch({ test: lib.request(what), block: true }); }

/// no-xhr-if prevent-xhr
function preventXhr(what) { const lib = aetherLib(); if (what) lib.onXhr({ test: lib.request(what), block: true }); }

/// no-window-open-if nowoif prevent-window-open window.open-defuser
function preventWindowOpen(pattern) {
    const lib = aetherLib(), hit = lib.matcher(pattern === "1" || pattern === "0" ? "" : pattern);
    lib.wrap(window, "open", original => function open(...a) { return hit(a.join(" ")) ? null : Reflect.apply(original, this, a); });
}

/// json-prune
function jsonPrune(remove, needles) {
    const lib = aetherLib(), prune = lib.pruner(remove, needles);
    lib.wrap(JSON, "parse", original => function parse(...a) { const o = Reflect.apply(original, this, a); try { prune(o); } catch { } return o; });
    lib.wrap(Response.prototype, "json", original => function json() { return Reflect.apply(original, this, []).then(o => { try { prune(o); } catch { } return o; }); });
}

/// json-prune-fetch-response
function jsonPruneFetch(remove, needles, ...options) {
    const lib = aetherLib(), i = options.indexOf("propsToMatch");
    lib.onFetch({ test: lib.request(i < 0 ? "" : options[i + 1]), edit: lib.jsonEdit(lib.pruner(remove, needles)) });
}

/// json-prune-xhr-response
function jsonPruneXhr(remove, needles, ...options) {
    const lib = aetherLib(), i = options.indexOf("propsToMatch");
    lib.onXhr({ test: lib.request(i < 0 ? "" : options[i + 1]), edit: lib.jsonEdit(lib.pruner(remove, needles)) });
}

/// trusted-replace-fetch-response trusted-rpfr trusted
function replaceFetch(pattern, replacement, what) {
    const lib = aetherLib();
    if (pattern) lib.onFetch({ test: lib.request(what), edit: t => t.replace(pattern === "*" ? /^.*$/s : lib.regex(pattern), replacement ?? "") });
}

/// trusted-replace-xhr-response trusted
function replaceXhr(pattern, replacement, what) {
    const lib = aetherLib();
    if (pattern) lib.onXhr({ test: lib.request(what), edit: t => t.replace(pattern === "*" ? /^.*$/s : lib.regex(pattern), replacement ?? "") });
}

/// remove-attr ra
function removeAttr(names, selector, when) {
    const list = names.split(/\s*\|\s*/), css = selector || list.map(n => `[${CSS.escape(n)}]`).join();
    const run = () => { for (const e of document.querySelectorAll(css)) for (const n of list) e.removeAttribute(n); };
    /stay/.test(when) ? aetherLib().whenChanged(run) : addEventListener("DOMContentLoaded", run, { once: true });
}

/// remove-class rc
function removeClass(names, selector, when) {
    const list = names.split(/\s*\|\s*/), css = selector || list.map(n => "." + CSS.escape(n)).join();
    const run = () => { for (const e of document.querySelectorAll(css)) e.classList.remove(...list); };
    /stay/.test(when) ? aetherLib().whenChanged(run) : addEventListener("DOMContentLoaded", run, { once: true });
}

/// remove-node-text rmnt
function removeNodeText(tag, pattern) {
    const hit = aetherLib().matcher(pattern), name = tag.toLowerCase();
    const observer = new MutationObserver(list => {
        for (const m of list) for (const n of m.addedNodes) {
            const e = n.nodeType === 3 ? n.parentNode : n;
            if (e && e.nodeName.toLowerCase() === name && e.textContent && hit(e.textContent)) e.textContent = "";
        }
    });
    observer.observe(document, { childList: true, subtree: true });
    addEventListener("load", () => setTimeout(() => observer.disconnect(), 5000), { once: true });
}

/// noeval-if prevent-eval-if
function preventEval(pattern) {
    const hit = aetherLib().matcher(pattern);
    window.eval = new Proxy(window.eval, { apply: (f, self, a) => hit(a[0]) ? undefined : Reflect.apply(f, self, a) });
}

/// noeval
function noEval() { window.eval = new Proxy(window.eval, { apply: () => undefined }); }

/// aether-store
function aetherStore(area, key, value) {
    const c = aetherLib().constant(value);
    try {
        if (value === "$remove$") area.removeItem(key);
        else if (c && typeof c.value !== "function") area.setItem(key, typeof c.value === "object" && c.value ? JSON.stringify(c.value) : String(c.value));
    } catch { }
}

/// set-local-storage-item
function setLocal(key, value) { aetherStore(localStorage, key, value); }

/// set-session-storage-item
function setSession(key, value) { aetherStore(sessionStorage, key, value); }

/// set-cookie
function setCookie(name, value, path) {
    if (/^(accept|reject|allow|deny|yes|no|on|off|true|false|ok|y|n|essential|necessary|required|dismissed?|closed?|hide|hidden|\d{1,3})$/i.test(value))
        document.cookie = `${encodeURIComponent(name)}=${value}; path=${path === "" ? "" : "/"}`;
}

/// remove-cookie cookie-remover
function removeCookie(pattern) {
    const hit = aetherLib().matcher(pattern);
    const run = () => {
        for (const c of document.cookie.split(";")) {
            const name = c.split("=")[0].trim();
            if (!name || !hit(name)) continue;
            const parts = location.hostname.split("."), gone = `${name}=; Max-Age=0`;
            document.cookie = gone; document.cookie = gone + "; path=/";
            for (let i = 0; i < parts.length - 1; ++i) document.cookie = `${gone}; path=/; domain=.${parts.slice(i).join(".")}`;
        }
    };
    run(); addEventListener("beforeunload", run);
}

/// nowebrtc
function noWebRtc() { if (window.RTCPeerConnection) window.RTCPeerConnection = class { constructor() { throw new DOMException("", "NotSupportedError"); } }; }

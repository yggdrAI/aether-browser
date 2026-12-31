// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

// Lets the user point at a part of the page and finds a selector for it that lasts.
(() => {
    window.__aetherPick?.end();
    const host = document.createElement("div"), root = host.attachShadow({ mode: "closed" });
    host.style.cssText = "all:initial;position:fixed;inset:0;z-index:2147483647;pointer-events:none";
    const box = document.createElement("div");
    box.style.cssText = "position:fixed;border:2px solid #8b5cf6;background:#8b5cf633;border-radius:6px;box-sizing:border-box;box-shadow:0 0 0 9999px #0005";
    root.append(box);
    document.documentElement.append(host);
    let target = null, fixed = false;
    // Names made by a build tool change with every release of a site.
    const steady = n => n.length > 1 && n.length < 40 && /^[a-zA-Z][\w-]*$/.test(n) && !/\d{3,}/.test(n) && !/(^|[-_])(?=[a-zA-Z0-9]*\d)(?=[a-zA-Z0-9]*[a-zA-Z])[a-zA-Z0-9]{5,}$/.test(n) && !/^(css|sc|jsx|svelte|emotion)-/.test(n);
    const count = s => { try { return document.querySelectorAll(s).length; } catch (e) { return 0; } };
    const names = e => {
        const out = [], tag = e.localName, classes = [...e.classList].filter(steady).slice(0, 4).map(c => "." + CSS.escape(c));
        if (e.id && steady(e.id)) out.push("#" + CSS.escape(e.id));
        for (const a of ["data-testid", "aria-label", "role", "name"]) { const v = e.getAttribute(a); if (v && v.length < 60 && !/["\\{}]|\d{3,}/.test(v)) out.push(`${tag}[${a}="${v}"]`); }
        if (classes.length) out.push(classes.join("").startsWith(".") && classes.length > 1 ? classes.join("") : tag + classes[0]);
        if (tag.includes("-")) out.push(tag);
        return out;
    };
    const place = e => { const p = e.parentElement; if (!p) return e.localName; const same = [...p.children].filter(c => c.localName === e.localName); return e.localName + (same.length > 1 ? `:nth-of-type(${same.indexOf(e) + 1})` : ""); };
    const selector = e => {
        const own = names(e).map(s => [s, count(s)]).filter(([, n]) => n > 0).sort((a, b) => a[1] - b[1])[0];
        if (own && own[1] <= 12) return own[0];
        let path = own ? own[0] : place(e);
        for (let p = e.parentElement; p && p !== document.body; p = p.parentElement) {
            const s = names(p).map(n => [n, count(n)]).filter(([, n]) => n > 0).sort((a, b) => a[1] - b[1])[0];
            if (s && s[1] === 1) return s[0] + (p === e.parentElement ? ">" : " ") + path;
            if (!own || p !== e.parentElement) path = place(p) + ">" + path;
        }
        return path;
    };
    const show = e => { target = e; const r = e.getBoundingClientRect(); Object.assign(box.style, { left: r.left + "px", top: r.top + "px", width: r.width + "px", height: r.height + "px" }); };
    const under = e => { const t = document.elementFromPoint(e.clientX, e.clientY); return t && t !== document.documentElement && t !== document.body ? t : null; };
    const stop = e => { e.preventDefault(); e.stopImmediatePropagation(); };
    const tell = () => { const s = selector(target); pick.result = { selector: s, count: count(s) }; };
    const on = {
        mousemove: e => { if (!fixed) { const t = under(e); if (t) show(t); } },
        mousedown: stop, mouseup: stop, pointerdown: stop, pointerup: stop, auxclick: stop,
        click: e => { stop(e); const t = under(e); if (t) { show(t); fixed = true; tell(); } },
        keydown: e => { if (e.key === "Escape") { stop(e); pick.end(); pick.result = { cancelled: true }; } },
        scroll: () => { if (target) show(target); }
    };
    for (const k in on) addEventListener(k, on[k], true);
    const pick = window.__aetherPick = {
        result: null,
        wider() { const p = target?.parentElement; if (p && p !== document.body && p !== document.documentElement) { show(p); tell(); } return this.result; },
        again() { fixed = false; this.result = null; },
        end() { for (const k in on) removeEventListener(k, on[k], true); host.remove(); }
    };
})()

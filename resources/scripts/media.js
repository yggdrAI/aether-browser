// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

// The media panel asks this for the most important video or sound of a page. Made when first needed.
(() => {
    if (window.__aetherMedia) return;
    let kept = null, graph = null, look = {}, from = NaN, to = NaN;
    const all = () => {
        const out = [], walk = root => { for (const e of root.querySelectorAll("video,audio")) out.push(e); for (const e of root.querySelectorAll("*")) if (e.shadowRoot) walk(e.shadowRoot); };
        walk(document);
        return out.filter(e => e.currentSrc || e.srcObject || e.readyState);
    };
    const pick = () => {
        const size = e => e.offsetWidth * e.offsetHeight, list = all();
        const next = list.filter(e => !e.paused && !e.ended).sort((a, b) => (a.muted - b.muted) || size(b) - size(a))[0] ?? (kept?.isConnected ? kept : list.sort((a, b) => size(b) - size(a))[0]) ?? null;
        if (next !== kept) { kept = next; from = to = NaN; }
        return kept;
    };
    // Sound of another site comes out silent when it is changed, so it is left alone.
    const own = e => !!e && !e.mediaKeys && (e.currentSrc.startsWith("blob:") || e.srcObject || e.crossOrigin !== null || (() => { try { return new URL(e.currentSrc).origin === location.origin; } catch (x) { return false; } })());
    const sound = e => {
        if (graph?.element === e) return graph;
        if (!own(e) || graph?.used?.has(e)) return null;
        const context = graph?.context ?? new AudioContext(), source = context.createMediaElementSource(e), night = context.createDynamicsCompressor(), gain = context.createGain();
        night.threshold.value = 0; night.ratio.value = 1;
        source.connect(night).connect(gain).connect(context.destination);
        const used = graph?.used ?? new WeakSet(); used.add(e);
        context.resume();
        return graph = { element: e, context, night, gain, used, evening: false };
    };
    const paint = e => {
        const f = [["brightness", 1], ["contrast", 1], ["saturate", 1]].filter(([k, d]) => (look[k] ?? d) !== d).map(([k]) => `${k}(${look[k]})`);
        if (f.length) e.style.setProperty("filter", f.join(" ")); else e.style.removeProperty("filter");
        const t = [look.mirror ? "scaleX(-1)" : "", (look.zoom ?? 1) !== 1 ? `scale(${look.zoom})` : ""].filter(Boolean);
        if (t.length) e.style.setProperty("scale", (look.mirror ? -1 : 1) * (look.zoom ?? 1) + " " + (look.zoom ?? 1)); else e.style.removeProperty("scale");
    };
    // The video fills the tab; everything around it is put aside.
    let filled = null;
    const fill = (e, on) => {
        filled?.remove(); filled = null;
        document.querySelectorAll("[data-aether-path]").forEach(p => p.removeAttribute("data-aether-path"));
        e.removeAttribute("data-aether-fill");
        if (!on || e.tagName !== "VIDEO") return;
        for (let p = e.parentElement; p; p = p.parentElement ?? p.getRootNode().host) p.setAttribute("data-aether-path", "");
        e.setAttribute("data-aether-fill", "");
        filled = document.createElement("style");
        filled.textContent = "[data-aether-path]{transform:none!important;filter:none!important;contain:none!important;perspective:none!important;will-change:auto!important;overflow:visible!important;clip-path:none!important;z-index:2147483646!important;container-type:normal!important;content-visibility:visible!important}html{overflow:hidden!important}"
            + "[data-aether-fill]{position:fixed!important;inset:0!important;width:100vw!important;height:100vh!important;max-width:none!important;max-height:none!important;object-fit:contain!important;background:#000!important;z-index:2147483647!important;margin:0!important}";
        document.head.append(filled);
    };
    setInterval(() => { if (kept && to > from && (kept.currentTime >= to || kept.currentTime < from - 1)) kept.currentTime = from; }, 100);
    window.__aetherMedia = {
        state() {
            const e = pick();
            if (!e) return null;
            const meta = navigator.mediaSession?.metadata, q = e.getVideoPlaybackQuality?.();
            return { title: meta?.title || document.title, artist: meta?.artist || "", time: e.currentTime, length: Number.isFinite(e.duration) ? e.duration : 0, paused: e.paused, rate: e.playbackRate, volume: e.volume, muted: e.muted, loop: e.loop,
                video: e.tagName === "VIDEO" && e.videoWidth > 0, width: e.videoWidth || 0, height: e.videoHeight || 0, frames: q?.totalVideoFrames ?? 0, dropped: q?.droppedVideoFrames ?? 0, boost: graph?.element === e ? graph.gain.gain.value : 1,
                canBoost: own(e), night: graph?.element === e && graph.evening, filled: !!filled, from: Number.isNaN(from) ? -1 : from, to: Number.isNaN(to) ? -1 : to,
                brightness: look.brightness ?? 1, contrast: look.contrast ?? 1, saturate: look.saturate ?? 1, zoom: look.zoom ?? 1, mirror: !!look.mirror };
        },
        act(what, value) {
            const e = pick();
            if (!e) return null;
            const s = { toggle: () => { if (e.paused) e.play()?.catch(() => {}); else e.pause(); }, pause: () => all().forEach(m => m.pause()), seek: () => e.currentTime = Math.max(0, Math.min(e.duration || 1e9, value)), skip: () => e.currentTime += value,
                rate: () => { e.defaultPlaybackRate = e.playbackRate = value; }, volume: () => { e.volume = value; e.muted = false; }, mute: () => e.muted = !e.muted, loop: () => e.loop = !e.loop,
                boost: () => { const g = sound(e); if (g) g.gain.gain.value = value; },
                night: () => { const g = sound(e); if (g) { g.evening = value; g.night.threshold.value = value ? -45 : 0; g.night.ratio.value = value ? 9 : 1; } },
                look: () => { look = { ...look, ...value }; paint(e); }, plain: () => { look = {}; paint(e); }, fill: () => fill(e, value),
                from: () => { from = e.currentTime; if (!(to > from)) to = NaN; }, to: () => { if (e.currentTime > from) to = e.currentTime; }, endless: () => { from = to = NaN; } }[what];
            s?.();
            return this.state();
        }
    };
})()

// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

// What AETHER does for single sites, as the user set it. `o` holds the settings,
// `host` the site. Works with style sheets where it can, because pages rebuild themselves.
(o, host) => {
    const is = name => host === name || host.endsWith("." + name);
    const css = [], hide = (...list) => css.push(...list.map(s => s + "{display:none!important}"));
    // The engine leaves out layout and drawing of what is far from the screen; the size is remembered.
    const lazy = (height, ...list) => { if (o.siteFast) css.push(...list.map(s => `${s}{content-visibility:auto;contain-intrinsic-size:auto ${height}px}`)); };
    const each = (ms, act) => setInterval(() => { if (!document.hidden) act(); }, ms);
    const ready = act => document.readyState === "loading" ? addEventListener("DOMContentLoaded", act, { once: true }) : act();

    if (is("youtube.com") && host !== "music.youtube.com") {
        lazy(140, "ytd-comment-thread-renderer", "ytd-compact-video-renderer", "ytd-video-renderer", "yt-lockup-view-model.ytd-item-section-renderer");
        if (o.siteFast) hide("#cinematics", "#cinematics-container"); // the glow around the player redraws all the time
        if (!o.ytShorts) hide("ytd-reel-shelf-renderer", "ytd-rich-shelf-renderer[is-shorts]", "ytd-guide-entry-renderer:has(a[title='Shorts'])", "ytd-mini-guide-entry-renderer[aria-label='Shorts']",
            "grid-shelf-view-model:has(ytm-shorts-lockup-view-model)", "ytd-video-renderer:has(a[href^='/shorts/'])", "ytd-rich-item-renderer:has(a[href^='/shorts/'])");
        if (!o.ytComments) hide("ytd-comments#comments", "#shorts-panel-container ytd-comments");
if (!o.ytRelated) hide("ytd-watch-flexy #related");
        if (!o.ytHome) hide("ytd-browse[page-subtype=home] ytd-rich-grid-renderer");
        if (!o.ytEndCards) hide(".ytp-ce-element", ".ytp-endscreen-content", ".ytp-fullscreen-grid", ".ytp-cards-teaser");
        const settle = () => {
            const player = document.getElementById("movie_player");
            if (location.pathname !== "/watch" || !player?.getPlayerState) return;
            const id = new URLSearchParams(location.search).get("v");
            if (player.__aether === id) return;
            if (![1, 2, 3].includes(player.getPlayerState())) return; // not there yet
            player.__aether = id;
            if (o.ytQuality !== "auto") {
                const have = player.getAvailableQualityLevels?.() ?? [], order = ["highres", "hd2880", "hd2160", "hd1440", "hd1080", "hd720", "large", "medium", "small", "tiny"];
                const best = order.slice(order.indexOf(o.ytQuality)).find(q => have.includes(q));
                if (best) player.setPlaybackQualityRange?.(best, best);
            }
            if (o.ytSpeed !== 1 && !player.getVideoData?.().isLive) player.setPlaybackRate?.(o.ytSpeed);
            // The page listens to its buttons only a while after the video has begun.
            let left = 8;
            const arrange = () => {
                if (player.__aether !== id || !left--) return;
                const flexy = document.querySelector("ytd-watch-flexy"), next = player.querySelector(".ytp-autonav-toggle [aria-checked],.ytp-autonav-toggle-button[aria-checked]");
                const wide = !o.ytTheatre || !flexy || flexy.hasAttribute("theater") || flexy.hasAttribute("fullscreen"), ends = o.ytNext || next?.getAttribute("aria-checked") === "false";
                if (!wide) player.querySelector(".ytp-size-button")?.click();
                if (!ends) next?.click();
                if (!wide || !ends) setTimeout(arrange, 900);
            };
            arrange();
        };
        ready(() => {
            document.addEventListener("yt-navigate-finish", settle);
            document.addEventListener("playing", settle, true);
            settle();
        });
        if (!o.ytAsks) each(30000, () => {
            if ("_lact" in window) window._lact = Date.now();
            const ask = document.querySelector("yt-confirm-dialog-renderer");
            if (ask?.offsetParent && document.querySelector("video")?.paused) ask.querySelector("#confirm-button button, #confirm-button")?.click();
        });
    }

    if (is("x.com") || is("twitter.com")) {
        if (o.siteFast) css.push("[data-testid=primaryColumn] *,[data-testid=TopNavBar] *{backdrop-filter:none!important}"); // blurs the moving timeline at every frame
        if (!o.xTrends) hide("[data-testid=sidebarColumn] section:has([data-testid=trend])", "[data-testid=sidebarColumn] aside");
        if (!o.xPromos) hide("a[href='/i/premium_sign_up']", "a[href^='/i/verified-']", "a[href='/i/grok']", "a[href='/i/monetization']", "[data-testid=super-upsell-UpsellCardRenderProperties]", "[data-testid=GrokDrawer]");
        if (!o.xCounts) css.push("article [role=group] [data-testid=app-text-transition-container]{visibility:hidden!important}");
        if (o.xWide) { hide("[data-testid=sidebarColumn]"); css.push("main [data-testid=primaryColumn]{max-width:min(980px,100%)!important;width:100%!important}", "main>div,main>div>div,main>div>div>div{width:100%!important;max-width:none!important}"); }
        if (o.xFollowing) {
            let done = "";
            const pick = () => {
                if (location.pathname !== "/home") { done = ""; return; }
                if (done) return;
                const tabs = document.querySelectorAll("[data-testid=primaryColumn] [role=tablist] [role=tab]");
                if (tabs.length < 2) return;
                done = "yes";
                if (tabs[1].getAttribute("aria-selected") !== "true") tabs[1].click();
            };
            ready(() => { pick(); each(700, pick); });
        }
    }

    // Long conversations: only the messages on screen are laid out and drawn.
    if (is("chatgpt.com") || is("chat.openai.com")) {
        lazy(420, "article[data-testid^='conversation-turn']", "[data-testid^='conversation-turn']");
        if (o.chatWide) css.push("main *{--thread-content-max-width:min(1400px,94%)!important}");
    }
    if (is("claude.ai")) {
        lazy(420, "[data-test-render-count]");
        if (o.chatWide) css.push("main .max-w-3xl,[data-test-render-count]{max-width:min(1400px,96%)!important}");
    }
    if (is("gemini.google.com")) {
        lazy(420, ".conversation-container");
        if (o.chatWide) css.push(".conversation-container,input-container,.input-area-container{max-width:min(1400px,96%)!important}");
    }

    if (!css.length) return "";
    const sheet = new CSSStyleSheet();
    for (const rule of css) try { sheet.insertRule(rule, sheet.cssRules.length); } catch (e) { /* a selector this engine does not know */ }
    document.adoptedStyleSheets = [...document.adoptedStyleSheets, sheet];
    return css.length;
}

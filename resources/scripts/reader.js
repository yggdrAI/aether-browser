// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

// Shows the article Readability found over the page. Runs in AETHER's own
// script world. Returns "" when done, or why not.
const old = document.getElementById("aether-reader");
if (old) { old.remove(); document.documentElement.style.overflow = ""; return "closed"; }
const article = new Readability(document.cloneNode(true), { serializer: e => e }).parse();
if (!article || article.length < 200) return "none";

const host = document.createElement("div");
host.id = "aether-reader";
host.style.cssText = "all:initial;position:fixed;inset:0;z-index:2147483647;display:block";
const root = host.attachShadow({ mode: "closed" });
const sheet = new CSSStyleSheet(), look = window.__aetherReader ?? {};
sheet.replaceSync(`
  main{position:absolute;inset:0;overflow:auto;background:${look.back ?? "#100f17"};color:${look.ink ?? "#e6e3f0"};
    font:${look.size ?? 19}px/1.65 ${look.serif === false ? "Inter,system-ui,sans-serif" : "Georgia,'Noto Serif',serif"};outline:none}
  article{max-width:40em;margin:0 auto;padding:3em 1.5em 6em;overflow-wrap:break-word}
  h1{font-size:1.75em;line-height:1.25;margin:0 0 .3em}h2{font-size:1.35em;line-height:1.3}h3,h4{font-size:1.1em}
  .by{opacity:.65;font-size:.8em;margin:0 0 2em;font-family:Inter,system-ui,sans-serif}
  a{color:${look.link ?? "#a78bfa"}}img,video,svg{max-width:100%;height:auto;border-radius:8px}figure{margin:1.5em 0}
  figcaption{font-size:.8em;opacity:.7}pre{overflow:auto;padding:1em;border-radius:8px;background:rgba(128,128,128,.15);font-size:.8em}
  blockquote{margin:1.2em 0;padding-left:1em;border-left:3px solid ${look.link ?? "#a78bfa"};opacity:.85}
  table{border-collapse:collapse;display:block;overflow:auto}td,th{border:1px solid rgba(128,128,128,.35);padding:.35em .6em}
  iframe{display:none}`);
root.adoptedStyleSheets = [sheet];
const main = document.createElement("main"), body = document.createElement("article");
const title = document.createElement("h1"), by = document.createElement("p");
main.tabIndex = -1;
title.textContent = article.title;
by.className = "by";
by.textContent = [article.byline, article.siteName ?? location.hostname, Math.max(1, Math.round(article.length / 1100)) + " min"].filter(Boolean).join("  ·  ");
article.content.querySelectorAll("script,style,iframe,object,embed,form").forEach(e => e.remove());
article.content.querySelectorAll("*").forEach(e => [...e.attributes].forEach(a => { if (/^on|^style$/i.test(a.name)) e.removeAttribute(a.name); }));
body.append(title, by, article.content);
main.append(body);
root.append(main);
document.documentElement.append(host);
document.documentElement.style.overflow = "hidden";
main.focus();
return "open";

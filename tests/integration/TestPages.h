// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "WebServer.h"

// The web sites the browser visits in the integration test.
inline void addTestPages(WebServer &server)
{
    using namespace Qt::StringLiterals;
    server.pages[u"news.test/"_s] = {R"(<!doctype html><title>News</title><style>body{background:#10c040;margin:0;height:3000px}</style>
        <h1>Hello findme findme</h1><div class=promo>PROMO</div><div class=generic-ad>AD</div><div class=keep>KEEP</div>
        <script>var player={one:1,two:2,three:3,rest:4};window.inline=1;window.adsAtStart=window.adsOn</script><script src="http://news.test:PORT/own.js"></script><script src="http://cdn.test:PORT/lib.js"></script>
        <script src="http://ads.test:PORT/ad.js"></script><img src="http://tracker.test:PORT/pixel.gif">
        <iframe src="http://frame.test:PORT/cookie"></iframe><textarea id=t style="position:absolute;left:0;top:200px;width:300px;height:80px"></textarea>)"};
    server.pages[u"/own.js"_s] = {"window.own=1", "text/javascript"};
    server.pages[u"/lib.js"_s] = {"window.lib=1", "text/javascript"};
    server.pages[u"/ad.js"_s] = {"window.ad=1", "text/javascript"};
    server.pages[u"/cookie"_s] = {"<title>Cookie</title>c", "text/html", "Set-Cookie: seen=1; Path=/\r\n"};
    server.pages[u"/tall"_s] = {"<title>Tall</title><body style='margin:0'><div style='height:2000px;background:#f00'></div><div style='height:1000px;background:#00f'></div>"};
    server.pages[u"/two"_s] = {"<title>Two</title><a id=a href='/three' style='position:absolute;left:0;top:0;width:200px;height:60px;background:red'>go</a>"};
    server.pages[u"/ahead"_s] = {"<title>Ahead</title><style>a{position:absolute;left:0;width:200px;height:40px;background:red}</style><a href='/plain' style='top:0'>p</a><a href='/query?x=1' style='top:80px'>q</a><a href='/logout' style='top:160px'>l</a>"};
    server.pages[u"/plain"_s] = {"<title>Plain</title>"};
    server.pages[u"/query"_s] = {"<title>Query</title>"};
    server.pages[u"/logout"_s] = {"<title>Out</title>"};
    server.pages[u"/tonews"_s] = {"<title>To news</title><a href='http://news.test:PORT/' style='position:absolute;left:0;top:0;width:200px;height:60px;background:red'>go</a>"};
    server.pages[u"/three"_s] = {"<title>Three</title>3"};
    server.pages[u"/popup"_s] = {"<title>Popup</title><script>window.open('/three')</script><a target=_blank href='/two' style='position:absolute;left:0;top:0;width:200px;height:60px;background:red'>w</a>"};
    server.pages[u"/redirect"_s] = {"<title>Redirect</title><script>setTimeout(()=>location='http://bait.test:PORT/three',50)</script>"};
    server.pages[u"/ask"_s] = {"<title>Ask</title><script>navigator.geolocation.getCurrentPosition(()=>document.title='yes',e=>document.title='no'+e.code)</script>"};
    server.pages[u"/alert"_s] = {"<title>Alert</title><script>setTimeout(()=>{document.title=prompt('Name?','x')},50)</script>"};
    server.pages[u"/mail"_s] = {"<title>Mail</title><a href='nosuchscheme:x' style='position:absolute;left:0;top:0;width:200px;height:60px'>w</a>"};
    QByteArray article = "<title>Article</title><nav>Menu Menu</nav><article><h1>Article</h1>";
    for (int i = 0; i < 12; ++i)
        article += "<p>Paragraph " + QByteArray::number(i) + ", with enough words, commas, and sentences to look like something a person wrote and another person would like to read in peace.</p>";
    server.pages[u"/article"_s] = {article + "</article><footer>Imprint</footer>"};
    server.pages[u"/signin"_s] = {"<title>Sign in</title><style>input{position:absolute;left:0;width:200px;height:30px}</style><form action='/three'><input id=u name=u autocomplete=username style='top:0'><input id=p type=password name=p style='top:60px'><button style='position:absolute;top:120px'>Go</button></form>"};
    server.pages[u"/form"_s] = {"<title>Form</title><form><input name=email id=m><input autocomplete='section-a given-name' id=f><input name=city id=c><select name=country id=l><option value=''><option value=DE>Germany</select>"
        "<input name=phone id=h style='position:absolute;left:-500px'><input name=street id=o style='opacity:0'><input name=coupon id=x></form><script>addEventListener('keydown',e=>{if(e.key==='F9')print()})</script>"};
    server.pages[u"/v1/chat/completions"_s] = {"data: {\"choices\":[{\"delta\":{\"content\":\"Good\"}}]}\n\ndata: {\"choices\":[{\"delta\":{\"content\":\" day\"}}]}\n\ndata: [DONE]\n\n", "text/event-stream"};
    server.pages[u"/claude"_s] = {"event: content_block_delta\ndata: {\"type\":\"content_block_delta\",\"index\":0,\"delta\":{\"type\":\"text_delta\",\"text\":\"Bonjour\"}}\n\nevent: message_delta\ndata: {\"type\":\"message_delta\",\"delta\":{\"stop_reason\":\"end_turn\"}}\n\n", "text/event-stream"};
    // Eight seconds of a quiet tone, and a video that is painted by the page itself.
    QByteArray tone(8 * 8000, char(128));
    for (qsizetype i = 0; i < tone.size(); ++i)
        tone[i] = char(128 + ((i / 10) % 2 ? 6 : -6));
    const auto word = [](quint32 v, int n) { QByteArray b; while (n--) { b += char(v & 255); v >>= 8; } return b; };
    server.pages[u"/tone.wav"_s] = {"RIFF" + word(quint32(36 + tone.size()), 4) + "WAVEfmt " + word(16, 4) + word(1, 2) + word(1, 2) + word(8000, 4) + word(8000, 4) + word(1, 2) + word(8, 2) + "data" + word(quint32(tone.size()), 4) + tone, "audio/wav"};
    server.pages[u"/sound"_s] = {"<title>Sound</title><audio id=a controls></audio><script>fetch('/tone.wav').then(r=>r.blob()).then(b=>a.src=URL.createObjectURL(b))</script>"};
    server.pages[u"/video"_s] = {"<title>Video</title><style>body{background:#fff}#box{transform:scale(1);width:320px;overflow:hidden}</style><p>before</p><div id=box><video id=v muted autoplay style='width:320px'></video></div><p>after</p><canvas id=c width=320 height=180></canvas>"
        "<script>const g=c.getContext('2d');setInterval(()=>{g.fillStyle='#d02040';g.fillRect(0,0,320,180)},40);v.srcObject=c.captureStream(25)</script>"};
    server.pages[u"/tube"_s] = {"<title>Tube</title><ytd-reel-shelf-renderer>S</ytd-reel-shelf-renderer><ytd-comments id=comments>C</ytd-comments><ytd-watch-flexy><div id=related>R</div></ytd-watch-flexy><div id=keep>K</div>"};
    server.pages[u"/missing"_s] = {"<title>Lost</title>our own page", "text/html", {}, 404};
    server.pages[u"/login"_s] = {"no", "text/plain", "WWW-Authenticate: Basic realm=\"x\"\r\n", 401};
    server.pages[u"/setup.sh"_s] = {"echo hi\n", "application/octet-stream", "Content-Disposition: attachment\r\n"};
    server.pages[u"/data.zip"_s] = {"PK", "application/zip", "Content-Disposition: attachment\r\n"};
}

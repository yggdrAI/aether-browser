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
    server.pages[u"/missing"_s] = {"<title>Lost</title>our own page", "text/html", {}, 404};
    server.pages[u"/login"_s] = {"no", "text/plain", "WWW-Authenticate: Basic realm=\"x\"\r\n", 401};
    server.pages[u"/setup.sh"_s] = {"echo hi\n", "application/octet-stream", "Content-Disposition: attachment\r\n"};
    server.pages[u"/data.zip"_s] = {"PK", "application/zip", "Content-Disposition: attachment\r\n"};
}

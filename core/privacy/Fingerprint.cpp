// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Fingerprint.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>

using namespace Qt::StringLiterals;

QString fingerprintScript(const QStringList &except)
{
    static const QString session = QString::number(QRandomGenerator::system()->generate64(), 16);
    // Proxies, with toString() answering for the original, look like native functions.
    static const QString code = uR"JS((()=>{
const up=location.ancestorOrigins,top=up&&up.length?up[up.length-1].replace(/^[a-z-]+:\/\/|:\d+$/g,''):location.hostname;
if(!top||@EXCEPT@.some(d=>top===d||top.endsWith('.'+d)))return;
let s=2166136261;for(const c of'@SESSION@'+top.split('.').slice(-3).join('.').replace(/^www\./,''))s=Math.imul(s^c.charCodeAt(0),16777619)>>>0;
const seed=s;
const next=()=>{s=s+0x6D2B79F5|0;let t=Math.imul(s^s>>>15,1|s);t=t+Math.imul(t^t>>>7,61|t)^t;return(t^t>>>14)>>>0};
const real=new WeakMap(),stand=(f,h)=>{const p=new Proxy(f,h);real.set(p,f);return p};
const wrap=(o,k,f)=>{const d=o&&Object.getOwnPropertyDescriptor(o,k);if(d&&typeof d.value==='function')Object.defineProperty(o,k,{...d,value:stand(d.value,{apply:f})})};
const value=(o,k,v)=>{const d=o&&Object.getOwnPropertyDescriptor(o,k);if(d&&d.get)Object.defineProperty(o,k,{...d,get:stand(d.get,{apply:(f,self,a)=>{Reflect.apply(f,self,a);return v}})})};
wrap(Function.prototype,'toString',(f,self,a)=>Reflect.apply(f,real.get(self)??self,a));
const noise=d=>{s=seed^d.length;for(let i=0;i<24;i++){const p=(next()%(d.length>>2))<<2;if(d[p+3])d[p+next()%3]^=1}return d};
const read=CanvasRenderingContext2D.prototype.getImageData,put=CanvasRenderingContext2D.prototype.putImageData,draw=CanvasRenderingContext2D.prototype.drawImage;
wrap(CanvasRenderingContext2D.prototype,'getImageData',(f,self,a)=>{const r=Reflect.apply(f,self,a);noise(r.data);return r});
const copy=c=>{try{if(!c.width||!c.height||c.width*c.height>4e6)return c;const n=document.createElement('canvas');n.width=c.width;n.height=c.height;const x=n.getContext('2d');draw.call(x,c,0,0);const i=read.call(x,0,0,n.width,n.height);noise(i.data);put.call(x,i,0,0);return n}catch{return c}};
for(const k of['toDataURL','toBlob'])wrap(HTMLCanvasElement.prototype,k,(f,self,a)=>Reflect.apply(f,copy(self),a));
const done=new WeakSet(),gain=1+(seed%1000)*1e-8;
wrap(window.AudioBuffer?.prototype,'getChannelData',(f,self,a)=>{const r=Reflect.apply(f,self,a);if(!done.has(r)){done.add(r);for(let i=0;i<r.length;i+=97)r[i]*=gain}return r});
for(const g of[window.WebGLRenderingContext,window.WebGL2RenderingContext])wrap(g?.prototype,'getParameter',(f,self,a)=>{const r=Reflect.apply(f,self,a);return a[0]===37445&&r?'Google Inc. (Intel)':a[0]===37446&&r?'ANGLE (Intel, Mesa Intel(R) UHD Graphics, OpenGL 4.6)':r});
value(Navigator.prototype,'hardwareConcurrency',8);value(Navigator.prototype,'deviceMemory',8);
delete Navigator.prototype.getBattery;
})())JS"_s;
    const QString list = QString::fromUtf8(QJsonDocument(QJsonArray::fromStringList(except)).toJson(QJsonDocument::Compact));
    return QString(code).replace(u"@EXCEPT@"_s, list).replace(u"@SESSION@"_s, session);
}

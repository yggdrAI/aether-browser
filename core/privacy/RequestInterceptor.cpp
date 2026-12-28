// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "RequestInterceptor.h"

#include "../storage/Settings.h"
#include "FilterEngine.h"
#include "Shield.h"

using namespace Qt::StringLiterals;
using Info = QWebEngineUrlRequestInfo;

namespace {
struct Kind {
    QString category; // for site rules
    QByteArray type;  // for filter lists
};

Kind kindOf(Info::ResourceType t)
{
    switch (t) {
    case Info::ResourceTypeSubFrame:
    case Info::ResourceTypeNavigationPreloadSubFrame: return {u"frame"_s, "sub_frame"};
    case Info::ResourceTypeStylesheet: return {u"style"_s, "stylesheet"};
    case Info::ResourceTypeScript:
    case Info::ResourceTypeWorker:
    case Info::ResourceTypeSharedWorker:
    case Info::ResourceTypeServiceWorker: return {u"script"_s, "script"};
    case Info::ResourceTypeImage:
    case Info::ResourceTypeFavicon: return {u"image"_s, "image"};
    case Info::ResourceTypeFontResource: return {u"font"_s, "font"};
    case Info::ResourceTypeMedia: return {u"media"_s, "media"};
    case Info::ResourceTypeXhr:
    case Info::ResourceTypeJson: return {u"xhr"_s, "xhr"};
    case Info::ResourceTypeWebSocket: return {u"xhr"_s, "websocket"};
    case Info::ResourceTypePing: return {u"other"_s, "ping"};
    case Info::ResourceTypeObject:
    case Info::ResourceTypePluginResource: return {u"other"_s, "object"};
    case Info::ResourceTypeCspReport: return {u"other"_s, "csp_report"};
    default: return {u"other"_s, "other"};
    }
}
}

void RequestInterceptor::interceptRequest(Info &info)
{
    const QUrl url = info.requestUrl();
    const QString scheme = url.scheme();
    const bool web = scheme.startsWith(u"http") || scheme.startsWith(u"ws");
    if (!web)
        return;

    const auto type = info.resourceType();
    if (type == Info::ResourceTypeMainFrame || type == Info::ResourceTypeNavigationPreloadMainFrame) {
        if (info.requestMethod() == "GET")
            if (const QUrl https = m_shield->upgrade(url); !https.isEmpty()) {
                info.redirect(https);
                return;
            }
        if (info.requestMethod() == "GET")
            if (const QUrl clean = m_shield->cleaned(url); !clean.isEmpty()) {
                info.redirect(clean);
                return;
            }
    } else {
        QUrl page = info.firstPartyUrl();
        if (page.host().isEmpty())
            page = info.initiator();
        const auto [category, name] = kindOf(type);
        if (m_shield->shouldBlock({url, page, category, name, info.requestMethod(), m_private})) {
            info.block(true);
            return;
        }
        // Other sites learn at most that a request came, not from where.
        if (m_settings->flag(u"trimReferrer"_s) && FilterEngine::registrableDomain(url.host()) != Shield::siteOf(page))
            info.setHttpHeader("Referer", "");
    }
    if (m_settings->flag(u"globalPrivacyControl"_s))
        info.setHttpHeader("Sec-GPC", "1");
}

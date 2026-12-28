// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Settings.h"

#include "Database.h"

#include <QJsonDocument>
#include <QJsonArray>
#include <QLoggingCategory>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

const QVariantMap &Settings::defaults()
{
    static const QVariantMap map = {
        // Appearance
        {u"theme"_s, u"dark"_s},
        {u"accent"_s, u"#8b5cf6"_s},
        {u"workspaceAccents"_s, true},
        {u"translucent"_s, true},
        {u"animations"_s, true},
        {u"surfaceColor"_s, u"#0c0c10"_s}, // darkest tone of the dark theme; the others follow
        {u"glassOpacity"_s, 0.80},
        {u"corners"_s, u"round"_s}, // square | soft | round
        {u"windowControls"_s, u"auto"_s}, // auto | show | hide
        {u"scene"_s, u"horizon"_s}, // new tab page: horizon | dawn | plain
        {u"tabPreviews"_s, true},
        {u"checkUpdates"_s, false},
        {u"updateSeen"_s, QString()},
        {u"textScale"_s, 1.0},
        {u"highContrast"_s, false},
        {u"tabLayout"_s, u"side"_s}, // side | top
        {u"splitRatio"_s, 0.5},
        {u"toolbarItems"_s, QVariantList{u"readLater"_s, u"reader"_s, u"split"_s}},
        {u"sidebarItems"_s, QVariantList{u"shield"_s, u"performance"_s, u"extensions"_s, u"downloads"_s, u"settings"_s}},
        {u"hiddenMenuItems"_s, QVariantList()},
        {u"readerFont"_s, u"serif"_s}, // serif | sans
        {u"readerSize"_s, 19},
        {u"sidebarWidth"_s, 264},
        {u"sidebarCollapsed"_s, false},
        {u"showResourceChip"_s, true},
        // General
        {u"startup"_s, u"restore"_s}, // restore | newtab | home
        {u"homePage"_s, u"aether://newtab"_s},
        {u"defaultZoom"_s, 1.0},
        {u"userName"_s, QString()},
        // Search
        {u"searchEngine"_s, u"google"_s},
        {u"customEngines"_s, QVariantList()},
        {u"searchSuggestions"_s, false}, // sends what is typed to the search engine
        // Privacy
        {u"saveHistory"_s, true},
        {u"historyDays"_s, 90},
        {u"httpsFirst"_s, true},
        {u"blockThirdPartyCookies"_s, true},
        {u"globalPrivacyControl"_s, true},
        {u"dnsMode"_s, u"secure"_s}, // secure (falls back) | strict | system
        {u"dnsProvider"_s, u"cloudflare-security"_s},
        {u"dnsCustom"_s, QString()},
        {u"cleanLinks"_s, true},
        {u"fingerprintProtection"_s, true},
        {u"trimReferrer"_s, false},
        {u"blockDangerous"_s, true},
        {u"purgeTrackers"_s, true},
        {u"webrtcPublicOnly"_s, true},
        {u"clearOnExit"_s, false},
        {u"savePasswords"_s, true},
        {u"neverSavePasswords"_s, QVariantList()}, // origins
        {u"translateTo"_s, QString()}, // empty: language of the desktop
        {u"translateAgreed"_s, false},
        // Assistant; off until a provider is chosen
        {u"assistantProvider"_s, QString()}, // anthropic | openai (any compatible server)
        {u"assistantUrl"_s, u"http://localhost:11434/v1"_s},
        {u"assistantModel"_s, QString()},
        {u"permCamera"_s, u"ask"_s}, // ask | block
        {u"permMicrophone"_s, u"ask"_s},
        {u"permLocation"_s, u"ask"_s},
        {u"permNotifications"_s, u"ask"_s},
        {u"permScreen"_s, u"ask"_s},
        {u"permClipboard"_s, u"ask"_s},
        {u"permFonts"_s, u"block"_s},
        // Shield
        {u"shieldLevel"_s, u"standard"_s}, // off | standard | strict
        {u"cosmeticFiltering"_s, true},
        {u"blockPopups"_s, true},
        {u"blockRedirects"_s, true},
        {u"autoUpdateLists"_s, true},
        {u"updateHours"_s, 96},
        // Scripts
        {u"firstPartyScripts"_s, u"allow"_s}, // allow | block
        {u"thirdPartyScripts"_s, u"allow"_s},
        // Performance
        {u"suspendEnabled"_s, true},
        {u"freezeMinutes"_s, 5},
        {u"suspendMinutes"_s, 30},
        {u"lazyRestore"_s, true},
        {u"cacheMb"_s, 320},
        // Downloads
        {u"downloadDir"_s, QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)},
        {u"warnUnsafeDownloads"_s, true},
        {u"notifyDownloads"_s, true},
        // Keyboard: action -> sequence, only the changed ones
        {u"shortcuts"_s, QVariantMap()},
        // Advanced
        {u"developerTools"_s, true},
        {u"forceDarkPages"_s, false},
        {u"smoothScrolling"_s, true},
        {u"compatUserAgent"_s, true},
    };
    return map;
}

Settings::Settings(Database *db, QObject *parent) : QQmlPropertyMap(this, parent), m_db(db)
{
    for (auto it = defaults().cbegin(); it != defaults().cend(); ++it)
        insert(it.key(), it.value());
    QSqlQuery q = db->run(u"SELECT key, value FROM settings"_s);
    while (q.next()) {
        const QString key = q.value(0).toString();
        const QJsonDocument doc = QJsonDocument::fromJson(q.value(1).toByteArray());
        if (defaults().contains(key) && doc.isArray())
            insert(key, accept(key, doc.array().at(0).toVariant()));
    }
}

QVariant Settings::accept(const QString &key, const QVariant &input) const
{
    // Values keep the type of their default; anything else falls back to it.
    const QVariant def = defaults().value(key);
    QVariant v = input;
    if (v.metaType() == QMetaType::fromType<QJSValue>())
        v = v.value<QJSValue>().toVariant();
    if (v.metaType() == def.metaType())
        return v;
    return v.convert(def.metaType()) ? v : def;
}

QVariant Settings::updateValue(const QString &key, const QVariant &input)
{
    if (!defaults().contains(key))
        return {};
    const QVariant v = accept(key, input);
    if (v != value(key)) {
        store(key, v);
        // QQmlPropertyMap applies the value after this returns.
        QMetaObject::invokeMethod(this, [this, key] { Q_EMIT changed(key); }, Qt::QueuedConnection);
    }
    return v;
}

void Settings::set(const QString &key, const QVariant &input)
{
    if (!defaults().contains(key)) {
        qWarning("unknown setting %s", qPrintable(key));
        return;
    }
    const QVariant v = accept(key, input);
    if (v == value(key))
        return;
    insert(key, v);
    store(key, v);
    Q_EMIT changed(key);
}

void Settings::reset(const QString &key)
{
    set(key, defaults().value(key));
}

void Settings::store(const QString &key, const QVariant &value)
{
    if (value == defaults().value(key)) {
        m_db->run(u"DELETE FROM settings WHERE key=?"_s, {key});
        return;
    }
    const QByteArray json = QJsonDocument(QJsonArray{QJsonValue::fromVariant(value)}).toJson(QJsonDocument::Compact);
    m_db->run(u"INSERT INTO settings VALUES(?,?) ON CONFLICT(key) DO UPDATE SET value=excluded.value"_s,
              {key, QString::fromUtf8(json)});
}

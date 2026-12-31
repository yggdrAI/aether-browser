// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Settings.h"

#include "Database.h"

#include <QJsonDocument>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>

using namespace Qt::StringLiterals;

const QVariantMap &Settings::defaults()
{
    static const QVariantMap map = {
        // Appearance
        {u"theme"_s, u"dark"_s}, // dark | light | auto
        {u"colours"_s, u"own"_s}, // own | wallpaper | desktop
        {u"lightColor"_s, u"#e9e8f0"_s}, // the same for the light theme
        {u"backdrop"_s, u"glow"_s}, // behind the glass: glow | wallpaper | picture
        {u"backdropPicture"_s, QString()},
        {u"backdropBlur"_s, 70},
        {u"backdropDim"_s, 0.5},
        {u"glassPages"_s, true}, // AETHER's own pages are glass too
        {u"accent"_s, u"#8b5cf6"_s},
        {u"workspaceAccents"_s, true},
        {u"translucent"_s, true},
        {u"animations"_s, true},
        {u"surfaceColor"_s, u"#0c0c10"_s}, // darkest tone of the dark theme; the others follow
        {u"glassOpacity"_s, 0.80},
        {u"corners"_s, u"round"_s}, // square | soft | round
        {u"windowControls"_s, u"auto"_s}, // auto | show | hide
        {u"scene"_s, u"horizon"_s}, // new tab page: horizon | dawn | aurora | peaks | picture | plain
        {u"wallpaper"_s, QString()}, // file for scene "picture"
        {u"wallpaperDim"_s, 0.3},
        {u"ntpClock"_s, true},
        {u"ntpClockFormat"_s, u"auto"_s}, // auto | 24 | 12
        {u"ntpGreeting"_s, true},
        {u"ntpStats"_s, true},
        {u"ntpSearch"_s, true},
        {u"ntpSites"_s, true},
        {u"ntpSitesCount"_s, 12},
        {u"ntpReading"_s, true},
        {u"tabPreviews"_s, true},
        {u"checkUpdates"_s, false},
        {u"updateSeen"_s, QString()},
        {u"textScale"_s, 1.0},
        {u"highContrast"_s, false},
        {u"tabLayout"_s, u"top"_s}, // top | side
        {u"tabWidth"_s, 230}, // widest tab in the row on top
        {u"sidebarSide"_s, u"left"_s}, // left | right
        {u"bookmarksBar"_s, u"newtab"_s}, // always | newtab | never
        {u"addressWidth"_s, u"centered"_s}, // centered | wide
        {u"density"_s, u"normal"_s}, // compact | normal | roomy
        {u"font"_s, QString()}, // empty: Inter
        {u"motionStyle"_s, u"smooth"_s}, // smooth | lively | fade
        {u"motion"_s, 1.0}, // length of animations
        {u"frost"_s, true}, // blur behind menus, panels and cards
        {u"glassBlur"_s, 0.6},
        {u"glassTint"_s, 0.58},
        {u"glassShine"_s, 0.8},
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
        {u"loadAhead"_s, true}, // fetch a link of the same site when the pointer rests on it
        {u"blockAutoplay"_s, false},
        {u"ramLimit"_s, 0}, // MB, 0 is none
        {u"cpuLimit"_s, 0}, // percent of the computer, 0 is none
        // Sites
        {u"siteFast"_s, true}, // lets the engine skip what is not on screen
        {u"ytQuality"_s, u"auto"_s},
        {u"ytSpeed"_s, 1.0},
        {u"ytTheatre"_s, false},
        {u"ytShorts"_s, true}, // what is shown
        {u"ytComments"_s, true},
        {u"ytRelated"_s, true},
        {u"ytHome"_s, true},
        {u"ytEndCards"_s, true},
        {u"ytNext"_s, true}, // plays the next video by itself
        {u"ytAsks"_s, true}, // "still watching?"
        {u"xTrends"_s, true},
        {u"xPromos"_s, true},
        {u"xCounts"_s, true},
        {u"xWide"_s, false},
        {u"xFollowing"_s, false}, // opens with the accounts one follows
        {u"chatWide"_s, false},
        {u"webPanels"_s, QVariantList()}, // [{name, url}] beside the page
        // Private windows
        {u"privateStrict"_s, false},
        {u"privateVeil"_s, true}, // covers the page while another window is in use
        {u"privateMinutes"_s, 0}, // closes after so long without use, 0 is never
        {u"privateEngine"_s, QString()}, // empty: as elsewhere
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

// What says something about the user or this computer stays out of the file.
static bool personal(const QString &key)
{
    static const QSet<QString> keys{u"neverSavePasswords"_s, u"downloadDir"_s, u"userName"_s, u"updateSeen"_s, u"translateAgreed"_s, u"wallpaper"_s, u"backdropPicture"_s};
    return keys.contains(key);
}

bool Settings::saveTo(const QUrl &file) const
{
    QJsonObject all;
    for (auto it = defaults().cbegin(); it != defaults().cend(); ++it)
        if (!personal(it.key()) && value(it.key()) != it.value())
            all[it.key()] = QJsonValue::fromVariant(value(it.key()));
    QSaveFile f(file.toLocalFile());
    return f.open(QIODevice::WriteOnly) && f.write(QJsonDocument(QJsonObject{{u"aetherSettings"_s, all}}).toJson()) > 0 && f.commit();
}

int Settings::loadFrom(const QUrl &file)
{
    QFile f(file.toLocalFile());
    if (f.size() > 1024 * 1024 || !f.open(QIODevice::ReadOnly))
        return -1;
    const QJsonValue all = QJsonDocument::fromJson(f.readAll()).object()[u"aetherSettings"_s];
    if (!all.isObject())
        return -1;
    const QVariantMap wanted = all.toObject().toVariantMap();
    int taken = 0;
    for (auto it = defaults().cbegin(); it != defaults().cend(); ++it) {
        if (personal(it.key()))
            continue;
        set(it.key(), wanted.value(it.key(), it.value()));
        QVariant given = wanted.value(it.key());
        taken += wanted.contains(it.key()) && given.convert(it.value().metaType());
    }
    return taken;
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

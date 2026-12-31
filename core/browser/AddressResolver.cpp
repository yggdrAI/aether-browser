// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "AddressResolver.h"

#include "../storage/Settings.h"

#include <QDir>
#include <QFileInfo>
#include <QHostAddress>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace {
QVariantMap entry(const char *id, const char *name, const char *keyword, const char *url)
{
    return {{u"id"_s, QString::fromLatin1(id)}, {u"name"_s, QString::fromLatin1(name)},
            {u"keyword"_s, QString::fromLatin1(keyword)}, {u"url"_s, QString::fromLatin1(url)},
            {u"builtin"_s, true}};
}

const QVariantList &builtins()
{
    static const QVariantList list = {
        entry("duckduckgo", "DuckDuckGo", "d", "https://duckduckgo.com/?q=%s"),
        entry("brave", "Brave Search", "b", "https://search.brave.com/search?q=%s"),
        entry("startpage", "Startpage", "s", "https://www.startpage.com/sp/search?query=%s"),
        entry("google", "Google", "g", "https://www.google.com/search?q=%s"),
        entry("wikipedia", "Wikipedia", "w", "https://en.wikipedia.org/w/index.php?search=%s"),
        entry("archwiki", "ArchWiki", "aw", "https://wiki.archlinux.org/index.php?search=%s"),
        entry("github", "GitHub", "gh", "https://github.com/search?q=%s"),
    };
    return list;
}
}

AddressResolver::AddressResolver(Settings *settings, QObject *parent) : QObject(parent), m_settings(settings)
{
    connect(settings, &Settings::changed, this, [this](const QString &key) {
        if (key == u"searchEngine" || key == u"customEngines")
            Q_EMIT enginesChanged();
    });
}

QVariantList AddressResolver::engines() const
{
    return builtins() + m_settings->value(u"customEngines"_s).toList();
}

QVariantMap AddressResolver::engine(const QString &id) const
{
    for (const QVariant &e : engines())
        if (e.toMap().value(u"id"_s) == id)
            return e.toMap();
    return builtins().first().toMap();
}

QString AddressResolver::engineName() const
{
    return engine(m_settings->text(u"searchEngine"_s)).value(u"name"_s).toString();
}

QUrl AddressResolver::searchUrl(const QString &terms, const QString &engineId) const
{
    const QString pattern = engine(engineId.isEmpty() ? m_settings->text(u"searchEngine"_s) : engineId)
                                .value(u"url"_s).toString();
    QString url = pattern;
    url.replace(u"%s"_s, QString::fromLatin1(QUrl::toPercentEncoding(terms)));
    return QUrl(url, QUrl::StrictMode);
}

QUrl AddressResolver::asAddress(const QString &raw) const
{
    const QString input = raw.trimmed();
    static const QRegularExpression space(u"\\s"_s);
    if (input.isEmpty())
        return {};

    // Paths may contain spaces.
    if (input.startsWith(u'/') || input.startsWith(u"~/")) {
        const QString path = input.startsWith(u'~') ? QDir::homePath() + input.mid(1) : input;
        if (QFileInfo::exists(path))
            return QUrl::fromLocalFile(path);
        return {};
    }
    if (input.contains(space))
        return {};

    static const QRegularExpression scheme(u"^([a-z][a-z0-9+.-]*):(.*)$"_s, QRegularExpression::CaseInsensitiveOption);
    if (const auto m = scheme.match(input); m.hasMatch()) {
        const QString s = m.captured(1).toLower();
        static const QStringList known = {u"http"_s, u"https"_s, u"file"_s, u"about"_s, u"aether"_s,
                                          u"view-source"_s, u"data"_s, u"blob"_s, u"mailto"_s, u"magnet"_s, u"tel"_s};
        // javascript: is a classic way to make people attack themselves.
        if (s == u"javascript")
            return {};
        if (known.contains(s) || m.captured(2).startsWith(u"//")) {
            const QUrl url = QUrl::fromUserInput(input);
            return s == u"http" || s == u"https" ? (url.host().isEmpty() ? QUrl() : url) : QUrl(input);
        }
    }

    // No scheme: something host-like, with an optional port and path.
    static const QRegularExpression hostLike(
        u"^(\\[[0-9a-f:.]+\\]|[^\\s/?#:@]+)(:\\d{1,5})?([/?#].*)?$"_s, QRegularExpression::CaseInsensitiveOption);
    const auto m = hostLike.match(input);
    if (!m.hasMatch())
        return {};
    QString host = m.captured(1).toLower();
    QString bare = host;
    if (bare.startsWith(u'['))
        bare = bare.mid(1, bare.size() - 2);
    const bool dottedQuad = QRegularExpression(u"^\\d{1,3}(\\.\\d{1,3}){3}$"_s).match(bare).hasMatch();
    const bool ip = (dottedQuad || host.startsWith(u'[')) && !QHostAddress(bare).isNull();
    const bool local = host == u"localhost" || host.endsWith(u".localhost");
    static const QRegularExpression named(u"^[\\p{L}\\p{N}_-]+(\\.[\\p{L}\\p{N}_-]+)*\\.(\\p{L}{2,}|xn--[a-z0-9-]+)\\.?$"_s);
    const bool withPort = !m.captured(2).isEmpty();
    if (!ip && !local && !named.match(host).hasMatch() && !(withPort && !host.contains(u'.')))
        return {};
    const bool plain = ip || local || withPort;
    const QUrl url((plain ? u"http://"_s : u"https://"_s) + input);
    return url.isValid() ? url : QUrl();
}

QUrl AddressResolver::resolve(const QString &raw, const QString &engine) const
{
    const QString input = raw.trimmed();
    if (input.isEmpty())
        return {};
    if (const QUrl url = asAddress(input); !url.isEmpty())
        return url;
    // "!w cats" or "w cats" uses the engine with that keyword.
    const qsizetype gap = input.indexOf(u' ');
    if (gap > 0) {
        QString word = input.left(gap);
        const bool bang = word.startsWith(u'!');
        if (bang)
            word.remove(0, 1);
        if (bang)
            for (const QVariant &v : engines()) {
                const QVariantMap e = v.toMap();
                if (e.value(u"keyword"_s).toString() == word)
                    return searchUrl(input.mid(gap + 1).trimmed(), e.value(u"id"_s).toString());
            }
    }
    return searchUrl(input, engine);
}

QString AddressResolver::display(const QUrl &url) const
{
    if (url.isEmpty() || url == QUrl(u"aether://newtab"_s) || url == QUrl(u"about:blank"_s))
        return {};
    return url.toDisplayString();
}

QString AddressResolver::addEngine(const QString &name, const QString &keyword, const QString &url)
{
    const QString n = name.trimmed(), k = keyword.trimmed().toLower(), u = url.trimmed();
    if (n.isEmpty())
        return tr("Give the search engine a name.");
    if (!u.contains(u"%s"))
        return tr("The address needs %s where the search terms go.");
    const QUrl probe(QString(u).replace(u"%s"_s, u"x"_s));
    if (!probe.isValid() || probe.host().isEmpty() || (probe.scheme() != u"https" && probe.scheme() != u"http"))
        return tr("That is not a valid web address.");
    for (const QVariant &e : engines()) {
        if (!k.isEmpty() && e.toMap().value(u"keyword"_s).toString() == k)
            return tr("The keyword “%1” is already used.").arg(k);
        if (e.toMap().value(u"name"_s).toString().compare(n, Qt::CaseInsensitive) == 0)
            return tr("There is already an engine with that name.");
    }
    QVariantList custom = m_settings->value(u"customEngines"_s).toList();
    custom.append(QVariantMap{{u"id"_s, u"custom-"_s + n.toLower().replace(u' ', u'-')}, {u"name"_s, n},
                              {u"keyword"_s, k}, {u"url"_s, u}, {u"builtin"_s, false}});
    m_settings->set(u"customEngines"_s, custom);
    return {};
}

void AddressResolver::removeEngine(const QString &id)
{
    QVariantList custom = m_settings->value(u"customEngines"_s).toList();
    custom.removeIf([&](const QVariant &e) { return e.toMap().value(u"id"_s) == id; });
    if (m_settings->text(u"searchEngine"_s) == id)
        m_settings->reset(u"searchEngine"_s);
    m_settings->set(u"customEngines"_s, custom);
}

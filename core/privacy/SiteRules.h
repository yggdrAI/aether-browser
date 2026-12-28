// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QHash>
#include <QObject>
#include <QVariantList>
#include <array>
#include <optional>
#include <unordered_map>

class Database;

// Per-site decisions made by the user.
//
// A rule says: on pages of <site>, for requests to <target>, for <category>,
// do <action>.
//   site      registrable domain of the page, or "*" for every site
//   target    a host, a registrable domain, "@1p" / "@3p" for first / third
//             party, or "*"
//   category  script, image, style, font, media, frame, xhr, other, or "*"
//   action    allow | block
// Four categories do not concern requests and use target "*":
//   shield     off | standard | strict
//   javascript allow | block   (the page's whole JavaScript, inline included)
//   cookies    allow | block
//   popup      allow | block
//
// The most specific rule wins: site before target before category. Temporary
// rules live in memory, win over stored ones and end with the program.
class SiteRules : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY changed)
public:
    explicit SiteRules(Database *db, QObject *parent = nullptr);
    int revision() const { return m_revision; }

    std::optional<QString> resolve(const QString &site, const QString &host, const QString &domain, bool thirdParty,
                                   const QString &category) const;

    // The rule for exactly these keys, or an empty string.
    Q_INVOKABLE QString exact(const QString &site, const QString &target, const QString &category) const;
    // The same for categories without a target, falling back to "*".
    Q_INVOKABLE QString option(const QString &site, const QString &category) const;
    // Sites with this rule, temporary ones included.
    QStringList sitesWith(const QString &category, const QString &action) const;
    Q_INVOKABLE bool isTemporary(const QString &site, const QString &target, const QString &category) const;
    Q_INVOKABLE void set(const QString &site, const QString &target, const QString &category, const QString &action,
                         bool temporary);
    Q_INVOKABLE void remove(const QString &site, const QString &target, const QString &category);
    Q_INVOKABLE void resetSite(const QString &site);
    Q_INVOKABLE void clearTemporary();
    Q_INVOKABLE void clearAll();
    // [{site, target, category, action, temporary}], for one site or for all.
    Q_INVOKABLE QVariantList list(const QString &site = {}) const;
    bool hasTemporary() const { return !m_temporary.isEmpty(); }

    static bool isValid(const QString &category, const QString &action);

Q_SIGNALS:
    void changed();

private:
    using Key = std::array<QString, 3>;
    struct Hash {
        size_t operator()(const Key &k) const { return qHashMulti(0, k[0], k[1], k[2]); }
    };
    using Rules = std::unordered_map<Key, QString, Hash>;
    struct Table {
        Rules rules;
        bool isEmpty() const { return rules.empty(); }
    };
    const QString *find(const Key &key) const;
    void bump() { ++m_revision; Q_EMIT changed(); }
    Database *m_db;
    Table m_temporary, m_stored;
    int m_revision = 0;
};

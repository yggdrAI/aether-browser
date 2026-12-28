// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <memory>

struct AetherFilter;

// C++ owner of one compiled engine from the Rust library. Immutable once
// built, so it may be compiled on a worker thread and then handed over.
class FilterEngine
{
public:
    enum Verdict { None = 0, Block = 1, Exception = 2, Important = 4 };

    struct Cosmetics {
        QStringList hide;
        QStringList styles; // "selector{style}"
        QString script;     // calls of the built-in scriptlets
        QStringList exceptions;
        bool genericHide = false; // the page is exempt from generic rules
    };

    // Rules in "trusted" may call every scriptlet, in "builtin" the harmless ones, in "plain" none.
    static std::shared_ptr<FilterEngine> compile(const QByteArray &plain, const QByteArray &builtin = {},
                                                 const QByteArray &trusted = {});
    static std::shared_ptr<FilterEngine> load(const QByteArray &serialized); // null if unusable
    ~FilterEngine();
    FilterEngine(const FilterEngine &) = delete;
    FilterEngine &operator=(const FilterEngine &) = delete;

    QByteArray serialize() const;
    int check(const QByteArray &url, const QByteArray &source, const QByteArray &type, const QByteArray &method,
              bool reportExceptions = false, QByteArray *rewritten = nullptr) const;
    Cosmetics cosmetics(const QByteArray &url) const;
    QStringList genericSelectors(const QStringList &classes, const QStringList &ids, const QStringList &exceptions) const;

    enum RuleKind { InvalidRule = 0, NetworkRule = 1, CosmeticRule = 2, IgnoredLine = 3 };
    static RuleKind ruleKind(const QString &rule);
    static QJsonObject summary(const QByteArray &list); // title, network, cosmetic, invalid

    // example.co.uk for www.example.co.uk; the host itself for IP addresses
    // and single names. Results are cached; UI thread only.
    static QString registrableDomain(const QString &host);

private:
    explicit FilterEngine(AetherFilter *handle) : m_handle(handle) {}
    AetherFilter *m_handle;
};

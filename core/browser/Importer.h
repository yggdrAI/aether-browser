// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QObject>
#include <QVariantList>

class Library;

// Takes over bookmarks and history from other browsers. Their files are copied
// first and only the copies are read, so a running browser is not disturbed.
class Importer : public QObject
{
    Q_OBJECT
public:
    explicit Importer(Library *library, const QString &home, QObject *parent = nullptr);
    Q_INVOKABLE QVariantList sources() const; // [{id, name}]
    // Returns {bookmarks, history} with the number of new entries, or {error}.
    Q_INVOKABLE QVariantMap run(const QString &id, const QString &workspace, bool bookmarks, bool history);

private:
    struct Source { QString id, name; bool firefox; };
    QList<Source> find() const;
    Library *m_library;
    QString m_home;
};

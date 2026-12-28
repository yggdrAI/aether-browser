// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QAbstractListModel>

class Settings;

// The keyboard shortcuts. Each action has a default that can be replaced.
class Shortcuts : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { ActionRole = Qt::UserRole, LabelRole, SequenceRole, DefaultRole, GroupRole };
    explicit Shortcuts(Settings *settings, QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE QVariantList list() const; // [{action, label, keys}]
    Q_INVOKABLE QString sequence(const QString &action) const;
    // Returns an error text, or an empty string. An empty sequence turns the
    // shortcut off.
    Q_INVOKABLE QString assign(const QString &action, const QString &sequence);
    Q_INVOKABLE void resetAll();
    // The text for a key press, or empty while only modifiers are held.
    Q_INVOKABLE QString describe(int key, int modifiers) const;

private:
    Settings *m_settings;
};

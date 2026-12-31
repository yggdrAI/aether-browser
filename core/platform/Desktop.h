// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QImage>
#include <QObject>
#include <QTimer>

// What the desktop looks like: its wallpaper, the colours in it, its accent and
// whether it is dark. Read only, and never sent anywhere.
class Desktop : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString wallpaper READ wallpaper NOTIFY changed)   // file, or empty
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)          // from the wallpaper
    Q_PROPERTY(QColor darkTone READ darkTone NOTIFY changed)
    Q_PROPERTY(QColor lightTone READ lightTone NOTIFY changed)
    Q_PROPERTY(QColor systemAccent READ systemAccent NOTIFY changed) // chosen in the desktop's settings; may be invalid
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
public:
    struct Palette {
        QColor accent, darkTone, lightTone;
        bool operator==(const Palette &) const = default;
    };
    explicit Desktop(const QString &home, QObject *parent = nullptr);

    QString wallpaper() const { return m_wallpaper; }
    int revision() const { return m_revision; }
    QColor accent() const { return m_palette.accent; }
    QColor darkTone() const { return m_palette.darkTone; }
    QColor lightTone() const { return m_palette.lightTone; }
    QColor systemAccent() const { return m_systemAccent; }
    bool dark() const { return m_dark; }

    Q_INVOKABLE void refresh();

    static Palette paletteOf(const QImage &image);
    // The first picture named in the notes a wallpaper program keeps.
    static QString pictureIn(const QString &text, const QString &home);

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void settingChanged(const QString &group, const QString &key, const class QDBusVariant &value);

private:
    void askPortal();
    void take(const QString &key, const QVariant &value);

    QString m_home, m_wallpaper;
    qint64 m_stamp = 0;
    Palette m_palette;
    QColor m_systemAccent;
    bool m_dark = true, m_busy = false;
    int m_revision = 0;
    QFileSystemWatcher m_watcher;
    QTimer m_soon;
};

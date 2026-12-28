// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Notifier.h"

#ifdef AETHER_HAS_DBUS
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#endif
#include <QGuiApplication>
#include <QUrl>
#include <QVariantMap>
#include <QWebEngineNotification>

using namespace Qt::StringLiterals;

#ifdef AETHER_HAS_DBUS
namespace {
const QString kService = u"org.freedesktop.Notifications"_s;
const QString kPath = u"/org/freedesktop/Notifications"_s;
}

Notifier::Notifier(QObject *parent) : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    bus.connect(kService, kPath, kService, u"ActionInvoked"_s, this, SLOT(onAction(uint, QString)));
    bus.connect(kService, kPath, kService, u"NotificationClosed"_s, this, SLOT(onClosed(uint, uint)));
}

uint Notifier::send(const QString &title, const QString &text, bool clickable)
{
    QDBusInterface service(kService, kPath, kService);
    service.setTimeout(2000);
    const QVariantMap hints{{u"desktop-entry"_s, QGuiApplication::desktopFileName()}};
    // The text comes from web pages; servers may read it as markup.
    const QDBusReply<uint> id = service.call(u"Notify"_s, u"AETHER"_s, 0u, QGuiApplication::desktopFileName(), title,
                                             text.toHtmlEscaped(),
                                             clickable ? QStringList{u"default"_s, tr("Open")} : QStringList(), hints, -1);
    return id.isValid() ? id.value() : 0;
}
#else
// Not connected to the notification centres of Windows and macOS yet. Sites are
// told that their notification was closed.
Notifier::Notifier(QObject *parent) : QObject(parent) {}
uint Notifier::send(const QString &, const QString &, bool) { return 0; }
#endif

void Notifier::show(const QString &title, const QString &text) { send(title, text, false); }

void Notifier::showWeb(QWebEngineNotification *n)
{
    n->setParent(this);
    // The site is always named, so that no page can pose as another program.
    const uint id = send(n->title(), n->message() + u"\n" + n->origin().host(), true);
    if (!id) {
        n->close();
        n->deleteLater();
        return;
    }
    m_web.insert(id, n);
    n->show();
}

void Notifier::onAction(uint id, const QString &)
{
    if (QWebEngineNotification *n = m_web.value(id))
        n->click();
}

void Notifier::onClosed(uint id, uint)
{
    if (QWebEngineNotification *n = m_web.take(id)) {
        n->close();
        n->deleteLater();
    }
}

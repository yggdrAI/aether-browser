// SPDX-FileCopyrightText: 2026 AETHER contributors
// SPDX-License-Identifier: Apache-2.0

#include "Shortcuts.h"

#include "../storage/Settings.h"

#include <QKeySequence>

using namespace Qt::StringLiterals;

namespace {
struct Action {
    const char *id, *label, *sequence, *group;
};
constexpr Action kActions[] = {
    {"newTab", "New tab", "Ctrl+T", "Tabs"},
    {"closeTab", "Close tab", "Ctrl+W", "Tabs"},
    {"reopenTab", "Reopen closed tab", "Ctrl+Shift+T", "Tabs"},
    {"duplicateTab", "Duplicate tab", "Ctrl+Shift+K", "Tabs"},
    {"nextTab", "Next tab", "Ctrl+Tab", "Tabs"},
    {"previousTab", "Previous tab", "Ctrl+Shift+Tab", "Tabs"},
    {"lastTab", "Go to the last tab", "Ctrl+9", "Tabs"},
    {"palette", "Command palette", "Ctrl+K", "Navigation"},
    {"searchTabs", "Search the open tabs", "Ctrl+Shift+A", "Tabs"},
    {"split", "Split view on or off", "Ctrl+Alt+S", "Tabs"},
    {"nextPane", "Go to the other half of a split view", "Ctrl+Alt+Right", "Tabs"},
    {"groupTab", "Put the tab in a group", "Ctrl+Alt+G", "Tabs"},
    {"tabLayout", "Tabs on top or at the side", "", "Tabs"},
    {"newWindow", "New window", "Ctrl+N", "Windows"},
    {"privateWindow", "New private window", "Ctrl+Shift+N", "Windows"},
    {"fullscreen", "Full screen", "F11", "Windows"},
    {"toggleSidebar", "Show or hide the sidebar", "Ctrl+B", "Windows"},
    {"nextWorkspace", "Next workspace", "Ctrl+Alt+Down", "Windows"},
    {"previousWorkspace", "Previous workspace", "Ctrl+Alt+Up", "Windows"},
    {"quit", "Quit AETHER", "Ctrl+Shift+Q", "Windows"},
    {"address", "Go to the address bar", "Ctrl+L", "Navigation"},
    {"back", "Back", "Alt+Left", "Navigation"},
    {"forward", "Forward", "Alt+Right", "Navigation"},
    {"reload", "Reload", "Ctrl+R", "Navigation"},
    {"hardReload", "Reload without the cache", "Ctrl+Shift+R", "Navigation"},
    {"home", "Home page", "Alt+Home", "Navigation"},
    {"find", "Find in page", "Ctrl+F", "Page"},
    {"zoomIn", "Zoom in", "Ctrl+=", "Page"},
    {"zoomOut", "Zoom out", "Ctrl+-", "Page"},
    {"zoomReset", "Reset the zoom", "Ctrl+0", "Page"},
    {"savePdf", "Save the page as PDF", "Ctrl+P", "Page"},
    {"bookmark", "Bookmark this page", "Ctrl+D", "Page"},
    {"readLater", "Read this page later", "Ctrl+Shift+L", "Page"},
    {"captureArea", "Take a picture of an area", "Ctrl+Alt+X", "Page"},
    {"capturePage", "Take a picture of the whole page", "Ctrl+Alt+P", "Page"},
    {"reader", "Reader view", "Ctrl+Alt+R", "Page"},
    {"translate", "Translate the page", "", "Page"},
    {"devTools", "Developer tools", "F12", "Page"},
    {"assistant", "Assistant", "Ctrl+Alt+A", "Open"},
    {"media", "Media controls", "Ctrl+Alt+M", "Page"},
    {"control", "Control and web apps", "Ctrl+Alt+C", "Open"},
    {"pickElement", "Remove something from the page", "Ctrl+Alt+E", "Page"},
    {"newIdentity", "New identity (private window)", "Ctrl+Alt+N", "Windows"},
    {"sessions", "Saved sessions", "", "Open"},
    {"history", "History", "Ctrl+H", "Open"},
    {"bookmarks", "Bookmarks", "Ctrl+Shift+O", "Open"},
    {"downloads", "Downloads", "Ctrl+J", "Open"},
    {"shield", "AETHER Shield", "Ctrl+Shift+S", "Open"},
    {"performance", "Performance", "Shift+Esc", "Open"},
    {"extensions", "Extensions", "", "Open"},
    {"settings", "Settings", "Ctrl+,", "Open"},
};
}

Shortcuts::Shortcuts(Settings *settings, QObject *parent) : QAbstractListModel(parent), m_settings(settings)
{
    connect(settings, &Settings::changed, this, [this](const QString &key) {
        if (key == u"shortcuts")
            Q_EMIT dataChanged(index(0), index(rowCount() - 1), {SequenceRole});
    });
}

int Shortcuts::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(std::size(kActions));
}

QHash<int, QByteArray> Shortcuts::roleNames() const
{
    return {{ActionRole, "action"}, {LabelRole, "label"}, {SequenceRole, "keys"},
            {DefaultRole, "defaultKeys"}, {GroupRole, "group"}};
}

QVariant Shortcuts::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= rowCount())
        return {};
    const Action &a = kActions[index.row()];
    switch (role) {
    case ActionRole: return QString::fromLatin1(a.id);
    case LabelRole: return tr(a.label);
    case SequenceRole: return sequence(QString::fromLatin1(a.id));
    case DefaultRole: return QString::fromLatin1(a.sequence);
    case GroupRole: return tr(a.group);
    }
    return {};
}

QVariantList Shortcuts::list() const
{
    QVariantList out;
    for (const Action &a : kActions)
        out.append(QVariantMap{{u"action"_s, QString::fromLatin1(a.id)}, {u"label"_s, tr(a.label)},
                               {u"keys"_s, sequence(QString::fromLatin1(a.id))}});
    return out;
}

QString Shortcuts::sequence(const QString &action) const
{
    const QVariantMap own = m_settings->value(u"shortcuts"_s).toMap();
    if (const auto it = own.constFind(action); it != own.constEnd())
        return it->toString();
    for (const Action &a : kActions)
        if (action == QLatin1StringView(a.id))
            return QString::fromLatin1(a.sequence);
    return {};
}

QString Shortcuts::assign(const QString &action, const QString &text)
{
    const QKeySequence wanted(text, QKeySequence::PortableText);
    if (!text.isEmpty()) {
        if (wanted.isEmpty() || wanted[0].key() == Qt::Key_unknown)
            return tr("That is not a key combination.");
        const auto mods = wanted[0].keyboardModifiers() & ~Qt::ShiftModifier;
        const bool functionKey = wanted[0].key() >= Qt::Key_F1 && wanted[0].key() <= Qt::Key_F35;
        if (!mods && !functionKey && wanted[0].key() != Qt::Key_Escape)
            return tr("Use Ctrl, Alt or a function key, or typing on pages would trigger it.");
        if (mods == Qt::ControlModifier && wanted[0].key() >= Qt::Key_1 && wanted[0].key() <= Qt::Key_8)
            return tr("Ctrl+1 to Ctrl+8 select tabs.");
        for (const Action &a : kActions) {
            const QString id = QString::fromLatin1(a.id);
            if (id != action && QKeySequence(sequence(id)) == wanted)
                return tr("Already used for “%1”.").arg(tr(a.label));
        }
    }
    QVariantMap own = m_settings->value(u"shortcuts"_s).toMap();
    own[action] = wanted.toString(QKeySequence::PortableText);
    m_settings->set(u"shortcuts"_s, own);
    return {};
}

void Shortcuts::resetAll()
{
    m_settings->reset(u"shortcuts"_s);
}

QString Shortcuts::describe(int key, int modifiers) const
{
    switch (key) {
    case Qt::Key_Control: case Qt::Key_Shift: case Qt::Key_Alt: case Qt::Key_Meta: case Qt::Key_AltGr:
    case Qt::Key_unknown: case 0:
        return {};
    case Qt::Key_Backtab: key = Qt::Key_Tab; break;
    }
    return QKeySequence(QKeyCombination(Qt::KeyboardModifiers(modifiers) & ~Qt::KeypadModifier, Qt::Key(key)))
        .toString(QKeySequence::PortableText);
}

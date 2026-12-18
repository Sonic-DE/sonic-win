/*
    KWin - the KDE window manager
    This file is part of the KDE project.

    SPDX-FileCopyrightText: 2016, 2017 Martin Gräßlin <mgraesslin@kde.org>

    SPDX-License-Identifier: GPL-2.0-or-later
*/
#pragma once

#include "input_event_spy.h"
#include <QList>
#include <QObject>

#include <KSharedConfig>

class QDBusArgument;

namespace Sonic::Ipc
{
class Client;
class Connection;
}

namespace KWin
{
class Xkb;
class KeyboardLayoutDBusInterface;

// On X11 the keyboard daemon owns the layouts, the switching shortcuts and the layout OSD.
// This follows it over Sonic IPC, keeps the internal xkb state in step and serves org.kde.keyboard.
class KWIN_EXPORT KeyboardLayout : public QObject, public InputEventSpy
{
    Q_OBJECT
public:
    struct LayoutNames
    {
        QString shortName;
        QString displayName;
        QString longName;
    };

    explicit KeyboardLayout(Xkb *xkb, const KSharedConfigPtr &config);

    ~KeyboardLayout() override;

    void init();

    uint layout() const;
    QList<LayoutNames> layouts() const;

    void switchToNextLayout();
    void switchToPreviousLayout();
    bool setLayout(uint index);

Q_SIGNALS:
    void layoutChanged(uint index);
    void layoutsReconfigured();

private:
    void onConnected(Sonic::Ipc::Connection *connection);
    void handleFrame(quint32 type, const QByteArray &payload);
    void send(qint32 message, const QByteArray &payload = {});

    Xkb *m_xkb;
    uint m_layout = 0;
    QList<LayoutNames> m_layouts;
    Sonic::Ipc::Client *m_client = nullptr;
    Sonic::Ipc::Connection *m_connection = nullptr;
    KeyboardLayoutDBusInterface *m_dbusInterface = nullptr;
};

class KeyboardLayoutDBusInterface : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.KeyboardLayouts")

public:
    explicit KeyboardLayoutDBusInterface(KeyboardLayout *parent);
    ~KeyboardLayoutDBusInterface() override;

    using LayoutNames = KeyboardLayout::LayoutNames;

public Q_SLOTS:
    void switchToNextLayout();
    void switchToPreviousLayout();
    bool setLayout(uint index);
    uint getLayout() const;
    QList<LayoutNames> getLayoutsList() const;

Q_SIGNALS:
    void layoutChanged(uint index);
    void layoutListChanged();

private:
    KeyboardLayout *m_keyboardLayout;
};

QDBusArgument &operator<<(QDBusArgument &argument, const KeyboardLayout::LayoutNames &layoutNames);
const QDBusArgument &operator>>(const QDBusArgument &argument, KeyboardLayout::LayoutNames &layoutNames);
}
Q_DECLARE_METATYPE(KWin::KeyboardLayout::LayoutNames)

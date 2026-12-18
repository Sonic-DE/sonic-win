/*
    SPDX-FileCopyrightText: 2026 Kristen McWilliam <kristen@kde.org>
    SPDX-FileCopyrightText: 2026 Joseph Crowell <joseph.w.crowell@gmail.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QDataStream>
#include <QMetaType>
#include <QString>
#include <QVector>

#include <Sonic/Ipc/Server>

// Protocol between the keyboard daemon (sonic-desktop-interface's kded_keyboard) and its clients:
// sonic-win's org.kde.keyboard service, the panel's keyboard layout applet and the login and
// lock screens' layout switcher. Installed by sonic-win as <SonicKeyboardLayout/KeyboardLayoutIpc.h>.
//
// Each message is one Sonic IPC frame: the message is the frame type and the
// payload holds only the fields listed here. The frame header carries
// protocolVersion; a peer speaking another version is rejected by the library.
enum Msg : qint32 {
    MSG_UNKNOWN = 0,
    HELLO = 1, // client → server, on every connect: no fields
    HELLO_REPLY, // server → client: bool accepted; followed by LAYOUTS_REPLY and LAYOUT_REPLY
    GET_LAYOUTS, // client → server
    LAYOUTS_REPLY, // server → client: QVector<LayoutEntry>
    GET_LAYOUT, // client → server
    LAYOUT_REPLY, // server → client: quint32
    SET_LAYOUT, // client → server: quint32
    SWITCH_NEXT, // client → server
    SWITCH_PREVIOUS, // client → server
    LAYOUTS_CHANGED, // server → client (push)
    LAYOUT_CHANGED, // server → client (push): quint32
    MSG_LAST,
};

// 2: Sonic IPC framing, with the message in the frame header.
constexpr quint16 protocolVersion = 2;
constexpr qint64 maxFramePayload = 64 * 1024 * 1024;

// Wire-format copy of the daemon's LayoutNames:
// {layoutUnit.layout(), displayName, Flags::getLongText(layoutUnit)}.
struct LayoutEntry
{
    QString shortName;
    QString displayName;
    QString longName;
};
Q_DECLARE_METATYPE(LayoutEntry)

inline QDataStream &operator<<(QDataStream &out, const LayoutEntry &entry)
{
    out << entry.shortName << entry.displayName << entry.longName;
    return out;
}

inline QDataStream &operator>>(QDataStream &in, LayoutEntry &entry)
{
    in >> entry.shortName >> entry.displayName >> entry.longName;
    return in;
}

// <RuntimeLocation>/kded_keyboard.sock, or Sonic IPC's checked per-user /tmp fallback.
// Empty when no safe location exists.
inline QString keyboardIpcSocketPath()
{
    return Sonic::Ipc::Server::userSocketPath(QStringLiteral("kded_keyboard.sock"));
}

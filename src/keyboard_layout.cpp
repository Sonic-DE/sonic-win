/*
    KWin - the KDE window manager
    This file is part of the KDE project.

    SPDX-FileCopyrightText: 2016, 2017 Martin Gräßlin <mgraesslin@kde.org>

    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "keyboard_layout.h"
#include "KeyboardLayoutIpc.h"
#include "xkb.h"

#include <QDBusConnection>
#include <QDBusMetaType>
#include <QIODevice>

#include <Sonic/Ipc/Client>
#include <Sonic/Ipc/Connection>
#include <Sonic/Logging/Log>

namespace KWin
{

KeyboardLayout::KeyboardLayout(Xkb *xkb, const KSharedConfigPtr &config)
    : QObject()
    , m_xkb(xkb)
{
    Q_UNUSED(config)
}

KeyboardLayout::~KeyboardLayout() = default;

void KeyboardLayout::init()
{
    m_dbusInterface = new KeyboardLayoutDBusInterface(this);
    connect(this, &KeyboardLayout::layoutChanged, m_dbusInterface, &KeyboardLayoutDBusInterface::layoutChanged);
    connect(this, &KeyboardLayout::layoutsReconfigured, m_dbusInterface, &KeyboardLayoutDBusInterface::layoutListChanged);

    const QString path = keyboardIpcSocketPath();
    if (path.isEmpty()) {
        sonicWarning() << "No safe location for the keyboard daemon's socket; org.kde.keyboard has no layouts";
        return;
    }
    m_client = new Sonic::Ipc::Client(protocolVersion, maxFramePayload, this);
    // Follows the keyboard daemon across restarts
    m_client->setReconnectInterval(2000);
    connect(m_client, &Sonic::Ipc::Client::connected, this, &KeyboardLayout::onConnected);
    connect(m_client, &Sonic::Ipc::Client::versionRejected, this, [](quint16 serverVersion) {
        sonicWarning() << "The keyboard daemon speaks protocol" << serverVersion << "; org.kde.keyboard can't follow the layout";
    });
    m_client->connectToServer(path);
}

uint KeyboardLayout::layout() const
{
    return m_layout;
}

QList<KeyboardLayout::LayoutNames> KeyboardLayout::layouts() const
{
    return m_layouts;
}

void KeyboardLayout::switchToNextLayout()
{
    send(SWITCH_NEXT);
}

void KeyboardLayout::switchToPreviousLayout()
{
    send(SWITCH_PREVIOUS);
}

bool KeyboardLayout::setLayout(uint index)
{
    if (!m_connection || index >= uint(m_layouts.size())) {
        return false;
    }
    QByteArray payload;
    {
        QDataStream s(&payload, QIODevice::WriteOnly);
        s << quint32(index);
    }
    send(SET_LAYOUT, payload);
    return true;
}

void KeyboardLayout::send(qint32 message, const QByteArray &payload)
{
    if (m_connection) {
        m_connection->send(message, payload);
    }
}

void KeyboardLayout::onConnected(Sonic::Ipc::Connection *connection)
{
    m_connection = connection;
    connect(connection, &Sonic::Ipc::Connection::frameReceived, this, &KeyboardLayout::handleFrame);
    connect(connection, &Sonic::Ipc::Connection::disconnected, this, [this, connection] {
        if (m_connection == connection) {
            m_connection = nullptr;
        }
    });
    send(HELLO);
}

void KeyboardLayout::handleFrame(quint32 type, const QByteArray &payload)
{
    QDataStream in(payload);

    switch (Msg(type)) {
    case HELLO_REPLY: {
        bool accepted = false;
        in >> accepted;
        if (!accepted) {
            sonicWarning() << "The keyboard daemon refused the connection";
        }
        break;
    }
    case LAYOUTS_REPLY:
    case LAYOUTS_CHANGED: {
        QVector<LayoutEntry> entries;
        in >> entries;
        m_layouts.clear();
        for (const LayoutEntry &entry : std::as_const(entries)) {
            m_layouts.append({entry.shortName, entry.displayName, entry.longName});
        }
        // The daemon applied the new layout configuration; read it into the internal xkb state too
        m_xkb->reconfigure();
        Q_EMIT layoutsReconfigured();
        break;
    }
    case LAYOUT_REPLY:
    case LAYOUT_CHANGED: {
        quint32 index = 0;
        in >> index;
        if (index < m_xkb->numberOfLayouts()) {
            m_xkb->switchToLayout(index);
        }
        if (m_layout != index) {
            m_layout = index;
            Q_EMIT layoutChanged(index);
        }
        break;
    }
    default:
        sonicWarning() << "Unknown message" << type << "from the keyboard daemon";
        break;
    }
}

static const QString s_keyboardService = QStringLiteral("org.kde.keyboard");
static const QString s_keyboardObject = QStringLiteral("/Layouts");

KeyboardLayoutDBusInterface::KeyboardLayoutDBusInterface(KeyboardLayout *parent)
    : QObject(parent)
    , m_keyboardLayout(parent)
{
    qRegisterMetaType<QList<LayoutNames>>("QList<LayoutNames>");
    qDBusRegisterMetaType<LayoutNames>();
    qDBusRegisterMetaType<QList<LayoutNames>>();

    QDBusConnection::sessionBus().registerObject(s_keyboardObject, this, QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals);
    QDBusConnection::sessionBus().registerService(s_keyboardService);
}

KeyboardLayoutDBusInterface::~KeyboardLayoutDBusInterface()
{
    QDBusConnection::sessionBus().unregisterService(s_keyboardService);
}

void KeyboardLayoutDBusInterface::switchToNextLayout()
{
    m_keyboardLayout->switchToNextLayout();
}

void KeyboardLayoutDBusInterface::switchToPreviousLayout()
{
    m_keyboardLayout->switchToPreviousLayout();
}

bool KeyboardLayoutDBusInterface::setLayout(uint index)
{
    return m_keyboardLayout->setLayout(index);
}

uint KeyboardLayoutDBusInterface::getLayout() const
{
    return m_keyboardLayout->layout();
}

QList<KeyboardLayoutDBusInterface::LayoutNames> KeyboardLayoutDBusInterface::getLayoutsList() const
{
    return m_keyboardLayout->layouts();
}

QDBusArgument &operator<<(QDBusArgument &argument, const KeyboardLayout::LayoutNames &layoutNames)
{
    argument.beginStructure();
    argument << layoutNames.shortName << layoutNames.displayName << layoutNames.longName;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, KeyboardLayout::LayoutNames &layoutNames)
{
    argument.beginStructure();
    argument >> layoutNames.shortName >> layoutNames.displayName >> layoutNames.longName;
    argument.endStructure();
    return argument;
}

}

#include "moc_keyboard_layout.cpp"

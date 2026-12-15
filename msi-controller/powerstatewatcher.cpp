// SPDX-FileCopyrightText: 2026 Fede2782
// SPDX-License-Identifier: GPL-3.0-or-later
#include "powerstatewatcher.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDebug>

namespace {
const QString upowerService = QStringLiteral("org.freedesktop.UPower");
const QString upowerPath = QStringLiteral("/org/freedesktop/UPower");
const QString upowerInterface = QStringLiteral("org.freedesktop.UPower");
const QString propertiesInterface = QStringLiteral("org.freedesktop.DBus.Properties");
}

PowerStateWatcher::PowerStateWatcher(QObject *parent)
    : QObject(parent)
{
    // QtDBus has no pointer-to-member form for D-Bus signals, so this takes
    // the slot as a SLOT() string.
    QDBusConnection::systemBus().connect(
        upowerService, upowerPath, propertiesInterface,
        QStringLiteral("PropertiesChanged"),
        this,
        SLOT(handlePropertiesChanged(QString, QVariantMap, QStringList)));

    // UPower is asked again whenever it gets a new owner. When it goes away
    // there's nothing to ask: asking would only get it activated again.
    auto *serviceWatcher = new QDBusServiceWatcher(upowerService, QDBusConnection::systemBus(),
                                                   QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(serviceWatcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &newOwner) {
                if (!newOwner.isEmpty()) {
                    checkPowerState();
                } else if (m_available) {
                    m_available = false;
                    emit availabilityChanged(false);
                }
            });

    // Read initial state
    bool ok = false;
    const bool onBattery = queryOnBattery(&ok);
    if (ok) {
        m_onBattery = onBattery;
        m_available = true;
    }
}

bool PowerStateWatcher::isOnBattery() const
{
    return m_onBattery;
}

bool PowerStateWatcher::isAvailable() const
{
    return m_available;
}

void PowerStateWatcher::checkPowerState()
{
    bool ok = false;
    const bool onBattery = queryOnBattery(&ok);
    if (!ok) {
        return;
    }

    if (!m_available) {
        m_available = true;
        m_onBattery = onBattery;
        emit availabilityChanged(true);
        emit powerStateChanged(m_onBattery);
        return;
    }

    if (onBattery != m_onBattery) {
        m_onBattery = onBattery;
        emit powerStateChanged(m_onBattery);
    }
}

void PowerStateWatcher::handlePropertiesChanged(const QString &interfaceName,
                                               const QVariantMap &changedProperties,
                                               const QStringList &invalidatedProperties)
{
    Q_UNUSED(invalidatedProperties);
    if (interfaceName == upowerInterface && changedProperties.contains(QStringLiteral("OnBattery"))) {
        checkPowerState();
    }
}

bool PowerStateWatcher::queryOnBattery(bool *ok) const
{
    // A plain Properties.Get rather than QDBusInterface::property(), which
    // only knows the properties the service's introspection data lists.
    QDBusMessage call = QDBusMessage::createMethodCall(upowerService, upowerPath, propertiesInterface,
                                                       QStringLiteral("Get"));
    call << upowerInterface << QStringLiteral("OnBattery");
    const QDBusReply<QDBusVariant> reply = QDBusConnection::systemBus().call(call);

    if (ok) {
        *ok = reply.isValid();
    }
    if (!reply.isValid()) {
        qInfo() << Q_FUNC_INFO << "UPower not available:" << reply.error().message();
        return false;
    }
    return reply.value().variant().toBool();
}

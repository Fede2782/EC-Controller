// SPDX-FileCopyrightText: 2026 Fede2782
// SPDX-License-Identifier: GPL-3.0-or-later
#include "powerprofilewatcher.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QDebug>

using namespace MsiControllerLib;

namespace {
const QString serviceName = QStringLiteral("org.freedesktop.UPower.PowerProfiles");
const QString objectPath = QStringLiteral("/org/freedesktop/UPower/PowerProfiles");
const QString interfaceName = QStringLiteral("org.freedesktop.UPower.PowerProfiles");
const QString propertiesInterface = QStringLiteral("org.freedesktop.DBus.Properties");
const QString activeProfileProperty = QStringLiteral("ActiveProfile");

const QString balancedName = QStringLiteral("balanced");
const QString powersaveName = QStringLiteral("power-saver");
const QString performanceName = QStringLiteral("performance");

// For the log: the profile's name, or "none" without one.
QString profileLogName(PowerProfile profile)
{
    return profile == PowerProfile::Invalid ? QStringLiteral("none") : powerProfileName(profile);
}
}

PowerProfile parsePowerProfile(const QString &name)
{
    if (name == balancedName) {
        return PowerProfile::Balanced;
    }
    if (name == powersaveName) {
        return PowerProfile::Powersave;
    }
    if (name == performanceName) {
        return PowerProfile::Performance;
    }
    return PowerProfile::Invalid;
}

QString powerProfileName(PowerProfile profile)
{
    switch (profile) {
    case PowerProfile::Balanced: return balancedName;
    case PowerProfile::Powersave: return powersaveName;
    case PowerProfile::Performance: return performanceName;
    case PowerProfile::Invalid: break;
    }
    return QString();
}

MsiEcMode shiftModeForPowerProfile(PowerProfile profile, MsiEcMode performanceMode)
{
    switch (profile) {
    case PowerProfile::Balanced: return MsiEcMode::ComfortShift;
    case PowerProfile::Powersave: return MsiEcMode::EcoShift;
    case PowerProfile::Performance:
        if (performanceMode == MsiEcMode::SportShift || performanceMode == MsiEcMode::TurboShift) {
            return performanceMode;
        }
        break;
    case PowerProfile::Invalid: break;
    }
    return MsiEcMode::InvalidMode;
}

PowerProfile powerProfileForShiftMode(MsiEcMode mode)
{
    switch (mode) {
    case MsiEcMode::ComfortShift: return PowerProfile::Balanced;
    case MsiEcMode::EcoShift: return PowerProfile::Powersave;
    case MsiEcMode::SportShift:
    case MsiEcMode::TurboShift: return PowerProfile::Performance;
    default: return PowerProfile::Invalid;
    }
}

PowerProfileWatcher::PowerProfileWatcher(QObject *parent)
    : QObject(parent)
{
    // QtDBus has no pointer-to-member form for D-Bus signals, so this takes
    // the slot as a SLOT() string.
    QDBusConnection::systemBus().connect(
        serviceName, objectPath, propertiesInterface,
        QStringLiteral("PropertiesChanged"),
        this,
        SLOT(handlePropertiesChanged(QString, QVariantMap, QStringList)));

    // A daemon started or restarted after us sends no PropertiesChanged for
    // the profile it starts with, so it's read again whenever the name gets
    // a new owner. When the name goes away there's nothing to ask: asking
    // would only get the daemon activated again.
    auto *serviceWatcher = new QDBusServiceWatcher(serviceName, QDBusConnection::systemBus(),
                                                   QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(serviceWatcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &newOwner) {
                bool ok = false;
                updateActiveProfile(newOwner.isEmpty() ? PowerProfile::Invalid
                                                       : queryActiveProfile(&ok));
                updateAvailable(ok);
            });

    m_activeProfile = queryActiveProfile(&m_available);
    qInfo() << Q_FUNC_INFO << "Active power profile:" << profileLogName(m_activeProfile);
}

PowerProfile PowerProfileWatcher::activeProfile() const
{
    return m_activeProfile;
}

bool PowerProfileWatcher::isAvailable() const
{
    return m_available;
}

void PowerProfileWatcher::setActiveProfile(PowerProfile profile)
{
    if (profile == PowerProfile::Invalid) {
        return;
    }

    QDBusMessage call = QDBusMessage::createMethodCall(serviceName, objectPath, propertiesInterface,
                                                       QStringLiteral("Set"));
    call << interfaceName << activeProfileProperty
         << QVariant::fromValue(QDBusVariant(powerProfileName(profile)));

    auto *pendingCall =
        new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(pendingCall, &QDBusPendingCallWatcher::finished, this,
            [](QDBusPendingCallWatcher *finished) {
                if (finished->isError()) {
                    qWarning() << Q_FUNC_INFO << finished->error();
                }
                finished->deleteLater();
            });
}

void PowerProfileWatcher::handlePropertiesChanged(const QString &changedInterface,
                                                  const QVariantMap &changedProperties,
                                                  const QStringList &invalidatedProperties)
{
    Q_UNUSED(invalidatedProperties);
    if (changedInterface == interfaceName && changedProperties.contains(activeProfileProperty)) {
        const QString name = changedProperties.value(activeProfileProperty).toString();
        updateActiveProfile(parsePowerProfile(name));
    }
}

PowerProfile PowerProfileWatcher::queryActiveProfile(bool *ok) const
{
    // A plain Properties.Get rather than QDBusInterface::property(), which
    // only knows the properties the daemon's introspection data lists, and
    // tuned-ppd's lists none.
    QDBusMessage call = QDBusMessage::createMethodCall(serviceName, objectPath, propertiesInterface,
                                                       QStringLiteral("Get"));
    call << interfaceName << activeProfileProperty;
    const QDBusReply<QDBusVariant> reply = QDBusConnection::systemBus().call(call);

    *ok = reply.isValid();
    if (!reply.isValid()) {
        qInfo() << Q_FUNC_INFO << "Power profile daemon not available:" << reply.error().message();
        return PowerProfile::Invalid;
    }
    return parsePowerProfile(reply.value().variant().toString());
}

void PowerProfileWatcher::updateActiveProfile(PowerProfile profile)
{
    if (profile == m_activeProfile) {
        return;
    }
    m_activeProfile = profile;
    qInfo() << Q_FUNC_INFO << "Active power profile:" << profileLogName(profile);
    emit activeProfileChanged(profile);
}

void PowerProfileWatcher::updateAvailable(bool available)
{
    if (available == m_available) {
        return;
    }
    m_available = available;
    emit availabilityChanged(available);
}

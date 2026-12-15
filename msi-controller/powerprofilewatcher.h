// SPDX-FileCopyrightText: 2026 Fede2782
// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef POWERPROFILEWATCHER_H
#define POWERPROFILEWATCHER_H

#include <QObject>
#include <QVariantMap>

#include "msicontrollerlib.h"

// The power profiles of org.freedesktop.UPower.PowerProfiles. Invalid stands
// for "no profile": the daemon isn't running, or it reported a name this
// application doesn't know.
enum class PowerProfile {
    Balanced,
    Powersave,
    Performance,
    Invalid,
};

// The daemon's profile names: "balanced", "power-saver", "performance".
PowerProfile parsePowerProfile(const QString &name);
QString powerProfileName(PowerProfile profile);

// The pairing between power profiles and performance (shift) modes:
// Powersave is Eco, Balanced is Comfort, and Performance is one of Sport
// and Turbo. Which one is up to the caller (performanceMode), because a
// machine with both lets the user choose. Each returns the invalid value
// when there's no counterpart.
MsiControllerLib::MsiEcMode shiftModeForPowerProfile(PowerProfile profile,
                                                     MsiControllerLib::MsiEcMode performanceMode);
PowerProfile powerProfileForShiftMode(MsiControllerLib::MsiEcMode mode);

// Follows and sets the active power profile of
// org.freedesktop.UPower.PowerProfiles on the system bus, the service of
// power-profiles-daemon and tuned-ppd that Plasma's and GNOME's power
// profile switches use. The daemon's legacy name, net.hadess.PowerProfiles,
// is deliberately not used: every supported distribution ships a daemon
// that has the new one.
//
// Changes arrive through PropertiesChanged, so nothing is polled. The
// daemon going away or coming back counts as a change too.
class PowerProfileWatcher : public QObject
{
    Q_OBJECT

public:
    explicit PowerProfileWatcher(QObject *parent = nullptr);

    PowerProfile activeProfile() const;

    // True while the daemon answers: false when it isn't running, and
    // again once it leaves the bus.
    bool isAvailable() const;

    // Asks the daemon to switch. activeProfile() changes only once the
    // daemon announces the switch, like any change made elsewhere.
    void setActiveProfile(PowerProfile profile);

signals:
    void activeProfileChanged(PowerProfile profile);
    void availabilityChanged(bool available);

private slots:
    void handlePropertiesChanged(const QString &interfaceName,
                                 const QVariantMap &changedProperties,
                                 const QStringList &invalidatedProperties);

private:
    PowerProfile queryActiveProfile(bool *ok) const;
    void updateActiveProfile(PowerProfile profile);
    void updateAvailable(bool available);

    PowerProfile m_activeProfile = PowerProfile::Invalid;
    bool m_available = false;
};

#endif // POWERPROFILEWATCHER_H

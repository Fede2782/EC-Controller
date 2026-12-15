// SPDX-FileCopyrightText: 2026 Fede2782
// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef POWERSTATEWATCHER_H
#define POWERSTATEWATCHER_H

#include <QObject>
#include <QVariantMap>

// Monitors AC power / on-battery state via org.freedesktop.UPower on system D-Bus.
//
// UPower is the standard power management service on all supported desktop
// environments (KDE Plasma, GNOME, XFCE, etc.). It announces every change of
// its OnBattery property - after a resume from suspend too - with
// PropertiesChanged, so following that signal is all it takes: nothing is
// polled, whether the window is shown or hidden in the tray. UPower leaving
// or (re)joining the bus is followed too, for isAvailable().
class PowerStateWatcher : public QObject
{
    Q_OBJECT

public:
    explicit PowerStateWatcher(QObject *parent = nullptr);

    bool isOnBattery() const;

    // True while UPower answers: false until it has answered once, and
    // again once it leaves the bus. Without an answer the state is unknown,
    // and nothing should act on it.
    bool isAvailable() const;

signals:
    // Also emitted when UPower answers after being unavailable.
    void powerStateChanged(bool onBattery);
    void availabilityChanged(bool available);

private slots:
    void handlePropertiesChanged(const QString &interfaceName,
                                 const QVariantMap &changedProperties,
                                 const QStringList &invalidatedProperties);

private:
    void checkPowerState();
    bool queryOnBattery(bool *ok = nullptr) const;

    bool m_onBattery = false;
    bool m_available = false;
};

#endif // POWERSTATEWATCHER_H

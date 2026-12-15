// SPDX-FileCopyrightText: 2026 Fede2782
// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QElapsedTimer>
#include <QList>
#include <QMainWindow>
#include <QMap>
#include <QPointer>
#include <functional>

#include "msicontrollerlib.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class BackendClient;
class DisplayRotation;
class FanSpeedMonitor;
class FeatureGroupBox;
class HardwareMonitor;
class KbdBacklightBrightnessClient;
class KdePowerManagementWatcher;
class KNotification;
class PowerProfileWatcher;
class PowerStateWatcher;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class TopicBoxArea;
class TrayIcon;

// The application window. It builds one topic box per feature this machine
// supports (one setupXxx() per feature, in default box order), owns every
// helper - backend client, monitors, tray, watchers - and handles the
// window's lifecycle. Every control that writes follows one pattern: it is
// registered with registerWriteControl(), writes only on user-originated
// signals, and is resynced from the hardware after every command (developer
// guide, §5).
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // Whether there's a tray the window can hide into right now.
    bool canHideToTray() const;

public slots:
    // Brings the window back from wherever it is - hidden in the tray,
    // minimized, or buried under other windows - and gives it focus. Also
    // what a second launch of the application ends up calling.
    void showAndActivate();

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

    // Follows the native window's expose events, see updateMonitorPolling().
    bool eventFilter(QObject *watched, QEvent *event) override;

    // Closing the window hides it into the tray when there is one; the
    // tray's Quit (or Quit Application) is the complete exit.
    void closeEvent(QCloseEvent *event) override;

    // Tracks when the window last lost focus - see toggleFromTray().
    void changeEvent(QEvent *event) override;

private slots:
    void onReloadTriggered();
    void onExitTriggered();
    void onAboutTriggered();
    void onAboutQtTriggered();
    void onEditModeToggled(bool editing);
    void onEditApplyClicked();
    void onEditDiscardClicked();
    void onShowAllFanSlotsToggled(bool showAll);
    void onBackendConnectionStateChanged(bool connected);
    void onCommandFinished(bool success);

private:
    // Builds the backend connection indicator in the status bar. Called
    // right after setupUi(), before anything can report a connection state.
    void setupStatusBar();
    void updateConnectionStatus();
    void setupHardwareOverview();
    void setupFanMode();
    void setupShiftMode();
    void setupBattery();
    void setupToggles();
    void setupKeyboardBacklight();

    // Creates the tray entry and wires its clicks and menu.
    void setupTray();

    // Wires Settings > Start at Login to the XDG autostart entry.
    void setupAutostart();

    // Wires Settings > Close to System Tray to toggle between hiding in tray and exiting.
    void setupCloseToTray();
    bool isCloseToTrayEnabled() const;

    // Registers the KDE global shortcuts (Milestone 10): Launch1 cycles the
    // performance mode, RotateWindows flips the display 180°. Does nothing
    // unless KDE's shortcut service is running.
    void setupGlobalShortcuts();

    // Moves to the next supported performance mode; the notification
    // follows once the backend confirms (see onCommandFinished()).
    void cycleShiftMode();
    void notifyCurrentShiftMode();
    void notifyAutoShiftMode(MsiControllerLib::MsiEcMode mode);
    void handlePowerStateChanged(bool onBattery);

    // The "Switch to Eco on battery" option: on battery, saves the current
    // performance mode and switches to Eco; on AC power, goes back to the
    // saved mode if the hardware is still in Eco. isInitialSync is set for
    // the check at startup or (re)connection, where an Eco mode found on
    // battery keeps the mode saved before shutting down.
    void applyPowerStatePolicy(bool isInitialSync);
    bool isEcoOnBatteryEnabled() const;

    // Forgets the mode to go back to - when the mode is chosen by hand, or
    // the option is turned off.
    void invalidateSavedShiftMode();

    // The "Sync with power profile" option keeps the performance mode and
    // the system power profile (PowerProfileWatcher) in step, both ways.
    // The profile leads whenever syncing starts: at startup, on every
    // backend (re)connection and when the option is turned on. After that,
    // a profile change switches the mode, and the mode found after every
    // backend command is passed on to the profile. It excludes the
    // Eco-on-battery option, since the two would fight over the mode.
    bool isPowerProfileSyncEnabled() const;
    bool isPowerProfileSyncSupported() const;
    void applyPowerProfileToShiftMode();
    void applyShiftModeToPowerProfile();

    // The mode the Performance profile stands for: Sport or Turbo, whichever
    // the user last picked by hand with the sync on, otherwise Sport if
    // supported, otherwise Turbo.
    MsiControllerLib::MsiEcMode performanceShiftMode() const;

    // Left click on the tray icon: hide the window into the tray if the
    // user was just looking at it, otherwise bring it forward.
    void toggleFromTray();
    void hideToTray();

    // The one complete exit. Every quit path goes through here, so anything
    // that must happen on the way out has a single place to live.
    void quitApplication();

    // Builds all topic boxes, the edit bar, and layout stretch. Called in
    // the constructor and by onReloadTriggered().
    void buildGui();

    // Tears down all topic boxes, the edit bar, watchers, and control
    // tracking lists before rebuilding or reloading the UI.
    void clearGui();

    // Wires up the Edit menu, builds the Apply/Discard bar, and applies
    // what they remember from the last session (box order, revealed fan
    // slots). Called once every topic box exists, since restoring an order
    // needs all of them registered.
    void setupEditMode();

    // Reset is only offered when it would change something: the Edit bar's
    // button is disabled while the boxes are already in their default
    // order.
    void updateResetOrderEnabled();

    // Shows or hides the fan rows that aren't part of the default set,
    // according to the Edit menu's "Show all fan slots" option.
    void updateFanSlotVisibility();

    // Resizes the window's height to exactly what its contents need,
    // capped by the screen. Qt grows a window when its contents grow but
    // never shrinks it again, so anything that reveals or hides a row (the
    // extra fan slots) has to ask for this explicitly or the window stays
    // permanently stretched.
    void fitWindowToContents();

    // Edit mode keeps whatever size the user gave the window. Entering
    // only adds the space the Apply/Discard bar needs; leaving takes exactly
    // that space back, so resizing done during the session is kept.
    void addEditBarSpace();
    void removeEditBarSpace();

    // The tallest the window can be on its current screen, leaving room
    // for its title bar and frame.
    int maxWindowHeight() const;

    // Temperatures and fan speeds are polled only while the window is on
    // screen, which Qt reports as the native window being exposed. Hidden
    // in the tray, minimized, on another virtual desktop or behind a locked
    // screen, it isn't. Exposure rather than show/hide events, because on
    // Wayland a minimized window gets no hide event: the compositor only
    // marks it suspended, which Qt turns into "not exposed".
    void updateMonitorPolling();

    // Shared by every msi-ec "mode" attribute (fan mode, shift mode, and
    // kbd backlight mode): builds a combo box with only the supported
    // modes, preselected from the attribute's current value, wired to
    // setMode and registered as a write control. Returns nullptr if none of
    // the given modes turned out to be supported. boxId is the stable
    // identifier its topic box is remembered under in the saved layout.
    QComboBox *setupModeDropdown(const QString &boxId, const QString &boxTitle,
                                  MsiControllerLib::MsiEcAttribute attr,
                                  const QList<MsiControllerLib::MsiEcMode> &modes);
    void syncModeSelection(QComboBox *combo, MsiControllerLib::MsiEcAttribute attr);
    QString modeLabel(MsiControllerLib::MsiEcMode mode) const;

    // Called when the user picks Advanced in the Fan mode dropdown: shows
    // the fan curve dialog and, only if it is accepted, applies the curves
    // and the mode. Cancelling puts the dropdown back and changes nothing.
    void selectAdvancedFanMode(QComboBox *fanModeCombo);

    // Writes the CPU curve, then the GPU curve (if there is one), then
    // switches to Advanced fan mode. Each step is sent only after the
    // previous one succeeded, so a rejected curve never leaves the fans in
    // Advanced mode.
    void applyAdvancedFanMode(const QString &cpuCurve, const QString &gpuCurve);

    // Adds one "label: checkbox" row for a boolean attribute to an existing
    // box: preselected from its current value, wired to setAttrValue(bool)
    // and registered as a write control. If confirmChange is given, it's
    // asked before the write goes out (with the new checked state) and can
    // veto the change - the checkbox then reverts to its previous state.
    QCheckBox *setupToggle(FeatureGroupBox *box, const QString &label, MsiControllerLib::MsiEcAttribute attr,
                            std::function<bool(bool checked)> confirmChange = nullptr);

    // Registers a widget that triggers backend writes: disabled whenever the
    // backend is disconnected, and re-synced to actual hardware state on
    // every command completion, successful or not. Every write-capable
    // control goes through this, so the disconnect/failure handling only
    // has to exist once.
    void registerWriteControl(QWidget *widget, std::function<void()> resync);

    // A write control is usable only while the backend is reachable and the
    // window isn't in Edit mode - clicking around a layout being rearranged
    // shouldn't be able to reach the EC.
    void updateWriteControlsEnabled();

    // Re-reads every registered write control from the hardware. Used after
    // each command and by Reload.
    void resyncAllControls();

    Ui::MainWindow *ui = nullptr;
    BackendClient *backend = nullptr;
    HardwareMonitor *hardwareMonitor = nullptr;
    FanSpeedMonitor *fanSpeedMonitor = nullptr;
    KbdBacklightBrightnessClient *kbdBacklightBrightness = nullptr;
    KdePowerManagementWatcher *kdePowerManagementWatcher = nullptr;
    PowerStateWatcher *powerWatcher = nullptr;
    PowerProfileWatcher *powerProfileWatcher = nullptr;

    // Holds every topic box and owns their ordering.
    TopicBoxArea *topicBoxes = nullptr;

    TrayIcon *trayIcon = nullptr;

    // Null when kscreen-doctor isn't installed.
    DisplayRotation *displayRotation = nullptr;

    // Set while a mode change requested from the Launch1 shortcut waits
    // for the backend's answer.
    bool shiftModeCyclePending = false;

    // Set while a change made by the Eco-on-battery option waits for the
    // backend's answer, with the mode it asked for.
    bool autoShiftModePending = false;
    MsiControllerLib::MsiEcMode autoShiftTargetMode = MsiControllerLib::MsiEcMode::EcoShift;

    // The mode to go back to on AC power, as its sysfs name; empty when
    // there's none. Also kept in QSettings, so it survives a restart.
    QString savedShiftModeBeforeEco;

    // Set while a mode change made to follow the power profile waits for
    // the backend's answer. A profile change arriving meanwhile is applied
    // once it's answered.
    bool powerProfileSyncPending = false;

    // The two options of the performance mode box, kept to enable each one
    // only while the other is off. Null when the option isn't supported.
    QCheckBox *ecoOnBatteryCheckBox = nullptr;
    QCheckBox *powerProfileSyncCheckBox = nullptr;

    // The performance-mode notification currently on screen, if any. Null
    // once it's closed - KNotification deletes itself.
    QPointer<KNotification> shiftModeNotification;

    // Restarted whenever the window loses focus, invalid while it has it.
    // Clicking the tray icon itself takes focus away from the window (to
    // the panel) before the click arrives, so "is the window active?" is
    // always false by then; "was it active a moment ago?" is the question
    // that actually tells a user looking at the window apart from one
    // whose window is buried.
    QElapsedTimer lastDeactivated;

    // Set once a complete exit has begun, so closeEvent() lets the window
    // actually close instead of hiding it.
    bool quitting = false;

    // The backend connection indicator in the status bar: a style-drawn
    // icon (so it never comes out blank on an incomplete icon theme) and
    // the state in words, with the full reason in the tooltip.
    QLabel *connectionIconLabel = nullptr;
    QLabel *connectionTextLabel = nullptr;

    // Pinned under the scroll area while an editing session is open: the
    // only way out of Edit mode is one of its two buttons.
    QWidget *editActionBar = nullptr;

    // The Edit bar's "Reset to Default", kept to enable and disable it as
    // the order changes.
    QPushButton *resetOrderButton = nullptr;

    // How much addEditBarSpace() grew the window, for removeEditBarSpace()
    // to take back. Zero outside an Edit session.
    QSize editBarSpace = QSize(0, 0);

    // The window is sized to its contents once, the first time it's shown.
    bool initialFitDone = false;

    // Null when the matching attribute isn't supported on this machine, in
    // which case its row was never added to the UI in the first place.
    QLabel *cpuTemperatureLabel = nullptr;
    QLabel *gpuTemperatureLabel = nullptr;

    // Null when this machine reports no fans at all through hwmon.
    FeatureGroupBox *fanSpeedsBox = nullptr;

    // Keyed by 1-based fan index, matching FanSpeedMonitor::fanSpeedRead().
    // Holds a label for every one of the 4 possible slots, including the
    // ones hidden by default and the ones the hardware doesn't report -
    // hiding a row is a layout concern, so the labels always exist.
    QMap<int, QLabel *> fanSpeedLabels;

    // The fan slots shown without "Show all fan slots" - the first few
    // populated ones, by slot number. Kept as the actual set rather than a
    // count because hwmon channel numbers need not be contiguous.
    QList<int> defaultFanSlots;

    QList<QWidget *> writeControls;
    QList<std::function<void()>> resyncCallbacks;
};
#endif // MAINWINDOW_H

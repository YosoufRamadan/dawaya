#pragma once

#include "medication.h"

#include <QList>
#include <QObject>
#include <QSet>
#include <QString>

#include <functional>
#include <memory>

// The part that talks to the operating system so alarms ring even when the app is closed.
// Each platform has its own implementation:
//   Android -> androidalarms.cpp (+ Java in android/src)
//   Desktop -> desktopalarms.cpp (rings inside the open app only, for testing)
//   iOS     -> iosalarms.mm (UNUserNotificationCenter; needs a Mac to build)
class AlarmPlatform : public QObject
{
    Q_OBJECT

public:
    using IsTaken = std::function<bool(const QString &doseKey)>;

    explicit AlarmPlatform(QObject *parent = nullptr) : QObject(parent) {}
    ~AlarmPlatform() override = default;

    // Replace every scheduled alarm with the alarms of these medicines.
    virtual void setSchedule(const QList<med::Medication> &medications) = 0;

    // Tell the system a dose was taken (or un-taken), so its "after" alarm stays quiet.
    virtual void setTaken(const QString &doseKey, bool taken) = 0;

    // Doses marked taken from the notification while the app was closed.
    virtual QSet<QString> takenFromSystem() const { return {}; }

    virtual void testAlarm(int seconds) = 0;

    // Desktop: ring this dose again after kSnoozeMinutes. (Android snoozes from the notification.)
    virtual void snooze(const QString &doseKey, const QString &title, const QString &body)
    {
        Q_UNUSED(doseKey) Q_UNUSED(title) Q_UNUSED(body)
    }

    // Opens the phone's share sheet (WhatsApp and the rest). Returns false when it could
    // only copy the text to the clipboard (desktop).
    virtual bool shareText(const QString &text);

    // Text another app shared into this one ("Share -> دوايا" on Android), handed out once.
    virtual QString takeIncomingText() { return {}; }

    virtual bool isMobile() const { return false; }
    virtual bool notificationsAllowed() const { return true; }
    virtual void requestNotificationPermission() {}
    virtual bool exactAlarmsAllowed() const { return true; }
    virtual void openExactAlarmSettings() {}
    virtual bool batteryUnrestricted() const { return true; }
    virtual void openBatterySettings() {}

signals:
    // Desktop only: an alarm that should be shown inside the app.
    void inAppAlarm(const QString &title, const QString &body, const QString &doseKey);

    // A permission changed (iOS answers the notification question asynchronously).
    void statusChanged();
};

std::unique_ptr<AlarmPlatform> createAlarmPlatform(AlarmPlatform::IsTaken isTaken);

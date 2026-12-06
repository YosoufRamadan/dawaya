#pragma once

#include "alarmplatform.h"
#include "sharelist.h"
#include "storage.h"

#include <QDate>
#include <QDateTime>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <memory>

// Everything the QML screens use: the medicines, today's doses, and the alarm settings.
class AppController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(App)
    QML_SINGLETON

    Q_PROPERTY(QVariantList medications READ medications NOTIFY medicationsChanged)
    Q_PROPERTY(QVariantList todayDoses READ todayDoses NOTIFY todayChanged)
    Q_PROPERTY(QString todayTitle READ todayTitle NOTIFY todayChanged)
    Q_PROPERTY(QString todayIso READ todayIso NOTIFY todayChanged)
    Q_PROPERTY(int takenToday READ takenToday NOTIFY todayChanged)
    Q_PROPERTY(QVariantMap nextDose READ nextDose NOTIFY todayChanged)
    Q_PROPERTY(QVariantList weekDays READ weekDays CONSTANT)
    Q_PROPERTY(QVariantList lowStock READ lowStock NOTIFY medicationsChanged)
    Q_PROPERTY(int snoozeMinutes READ snoozeMinutes CONSTANT)
    Q_PROPERTY(int beforeMinutes READ beforeMinutes CONSTANT)
    Q_PROPERTY(int afterMinutes READ afterMinutes CONSTANT)
    Q_PROPERTY(bool isMobile READ isMobile CONSTANT)
    Q_PROPERTY(bool isAndroid READ isAndroid CONSTANT)
    Q_PROPERTY(bool isIos READ isIos CONSTANT)
    Q_PROPERTY(bool notificationsAllowed READ notificationsAllowed NOTIFY permissionsChanged)
    Q_PROPERTY(bool exactAlarmsAllowed READ exactAlarmsAllowed NOTIFY permissionsChanged)
    Q_PROPERTY(bool batteryUnrestricted READ batteryUnrestricted NOTIFY permissionsChanged)

public:
    AppController(const QString &dataFile, std::unique_ptr<AlarmPlatform> alarms, QObject *parent = nullptr);
    ~AppController() override;

    // QML singleton: hands out the instance created in main().
    static AppController *create(QQmlEngine *, QJSEngine *);
    static inline AppController *instance = nullptr;

    QVariantList medications() const;
    QVariantList todayDoses() const { return m_today; }
    QString todayTitle() const;
    QString todayIso() const { return m_todayDate.toString(Qt::ISODate); }
    int takenToday() const { return m_takenToday; }
    QVariantMap nextDose() const { return m_nextDose; }
    QVariantList weekDays() const;
    QVariantList lowStock() const;
    int snoozeMinutes() const;
    int beforeMinutes() const;
    int afterMinutes() const;
    bool isMobile() const;
#if defined(Q_OS_ANDROID)
    bool isAndroid() const { return true; }
#else
    bool isAndroid() const { return false; }
#endif
#if defined(Q_OS_IOS)
    bool isIos() const { return true; }
#else
    bool isIos() const { return false; }
#endif
    bool notificationsAllowed() const;
    bool exactAlarmsAllowed() const;
    bool batteryUnrestricted() const;
    bool isDoseTaken(const QString &doseKey) const { return m_storage.taken.contains(doseKey); }

    // Returns an error message for the form, or an empty string when saved.
    Q_INVOKABLE QString saveMedication(const QVariantMap &data);
    Q_INVOKABLE void deleteMedication(const QString &id);
    Q_INVOKABLE void setMedicationActive(const QString &id, bool active);
    Q_INVOKABLE QVariantMap medication(const QString &id) const;
    Q_INVOKABLE void setTaken(const QString &doseKey, bool taken);
    Q_INVOKABLE void snooze(const QString &doseKey, const QString &title, const QString &body);

    // Sharing lists of medicines (WhatsApp and the like).
    Q_INVOKABLE QString shareTextFor(const QStringList &ids) const;
    Q_INVOKABLE bool shareMedications(const QStringList &ids); // false = copied to clipboard
    Q_INVOKABLE QString clipboardText() const;
    Q_INVOKABLE bool looksLikeSharedList(const QString &text) const;
    Q_INVOKABLE QVariantMap readSharedList(const QString &text); // {error, items[]}
    Q_INVOKABLE int importSharedList(const QVariantList &indexes);
    Q_INVOKABLE QString takeIncomingShare();
    // A list that came in through its link (or "Share -> دوايا"): add every medicine you
    // don't already have, right away. {error, added[names], skipped[names]}
    Q_INVOKABLE QVariantMap addSharedListNow(const QString &text);
    Q_INVOKABLE void undoLastImport();
    // iPhone: "dawaya://import?l=..." from the link page (registered in main.cpp).
    Q_INVOKABLE void openUrl(const QUrl &url);

    // "آخر يوم: الخميس 11 ديسمبر" for a course of courseDays starting on startIso (empty = today).
    Q_INVOKABLE QString courseEndText(int courseDays, const QString &startIso) const;

    // Calendar: the weeks of a month (Saturday first), and one day's doses.
    Q_INVOKABLE QVariantList monthDays(int year, int month) const;
    Q_INVOKABLE QVariantMap dayInfo(const QString &isoDate) const;
    Q_INVOKABLE QVariantList dosesFor(const QString &isoDate) const;
    Q_INVOKABLE QString monthTitle(int year, int month) const;

    Q_INVOKABLE QString formatTime(const QString &hhmm) const;
    Q_INVOKABLE QString daysText(int dayMask) const;

    Q_INVOKABLE void requestNotificationPermission();
    Q_INVOKABLE void openExactAlarmSettings();
    Q_INVOKABLE void openBatterySettings();
    Q_INVOKABLE void testAlarm();

    // Re-read "taken" marks made from notifications and recompute today's list.
    Q_INVOKABLE void refresh();

    // Development helper: replaces the data with sample medicines around the current time.
    // With alarmsSoon ("--tour"), two more medicines are due 7 minutes from now, so their
    // "before" alarm rings a minute or two after the app opens. Returns that dose time.
    QDateTime loadDemoData(bool alarmsSoon = false);

signals:
    void medicationsChanged();
    void todayChanged();
    void permissionsChanged();
    void alarmRaised(const QString &title, const QString &body, const QString &doseKey);
    void storageError(const QString &message);
    void sharedListReceived();

private:
    void persist();
    void medicationsEdited(); // save, re-arm the alarms, refresh the screens
    QString addShared(const med::SharedMedication &shared); // returns the new id
    bool hasMedicationNamed(const QString &name) const;
    void reschedule();
    void rebuildToday();
    QVariantList doseItems(const QDate &date, const QDateTime &now) const;
    med::Medication *findMedication(const QString &id);
    void useDose(const QString &doseKey, bool taken); // updates the pill box of that dose's medicine
    bool isTaken(const QString &doseKey) const { return isDoseTaken(doseKey); }

    med::Storage m_storage;
    std::unique_ptr<AlarmPlatform> m_alarms;
    QTimer m_tick;
    QDate m_todayDate;
    QVariantList m_today;
    QVariantMap m_nextDose;
    int m_takenToday = 0;
    QList<med::SharedMedication> m_pendingImport;
    QString m_incomingShare;
    QStringList m_lastImportIds; // for undoLastImport()
};

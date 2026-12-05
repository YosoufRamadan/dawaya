#include "alarmplatform.h"

#include "schedule.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJniObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>

namespace {

constexpr char kBridge[] = "com/medreminder/app/AlarmBridge";

QJniObject context()
{
    return QNativeInterface::QAndroidApplication::context();
}

QByteArray sig(const char *args, const char *ret)
{
    return QByteArray("(Landroid/content/Context;") + args + ")" + ret;
}

bool callBool(const char *method)
{
    return QJniObject::callStaticMethod<jboolean>(kBridge, method, sig("", "Z").constData(),
                                                  context().object());
}

void callVoid(const char *method)
{
    QJniObject::callStaticMethod<void>(kBridge, method, sig("", "V").constData(), context().object());
}

// Android: alarms are kept by AlarmManager, so they ring with the app closed and after a reboot.
// The Java side (android/src/com/medreminder/app) repeats each alarm on its days.
class AndroidAlarms final : public AlarmPlatform
{
public:
    void setSchedule(const QList<med::Medication> &medications) override
    {
        QJsonArray slotList;
        for (const med::Medication &m : medications) {
            if (!m.active)
                continue;
            for (const QTime &t : m.times) {
                QJsonObject slot;
                slot[QStringLiteral("id")] = m.id + u'|' + med::timeToString(t);
                slot[QStringLiteral("medId")] = m.id;
                slot[QStringLiteral("name")] = m.name;
                slot[QStringLiteral("dosage")] = m.dosage;
                slot[QStringLiteral("notes")] = m.notes;
                slot[QStringLiteral("hour")] = t.hour();
                slot[QStringLiteral("minute")] = t.minute();
                slot[QStringLiteral("days")] = m.days;
                // Last moment of the course; Java stops repeating after it.
                slot[QStringLiteral("until")] = m.endDate.isValid()
                    ? QDateTime(m.endDate, QTime(23, 59, 59)).toMSecsSinceEpoch() : qint64(0);
                slotList.append(slot);
            }
        }

        // "The box is running low" reminders, at 10:00 on the day it gets low.
        QJsonArray refills;
        const QDateTime now = QDateTime::currentDateTime();
        for (const med::Medication &m : medications) {
            const med::Supply supply = med::supplyOf(m, now.date());
            if (!supply.lowOn.isValid())
                continue;
            QDateTime at(supply.lowOn, QTime(med::kRefillAlertHour, 0));
            if (at <= now) // already low: next 10:00
                at = QDateTime(now.time() < QTime(med::kRefillAlertHour, 0) ? now.date() : now.date().addDays(1),
                               QTime(med::kRefillAlertHour, 0));
            QJsonObject refill;
            // What the box will hold on that day, if every dose until then is taken.
            med::Medication projected = m;
            projected.stock = std::max(0.0, m.stock - supply.perDay * now.date().daysTo(at.date()));
            refill[QStringLiteral("medId")] = m.id;
            refill[QStringLiteral("title")] = med::refillTitle(projected);
            refill[QStringLiteral("body")] = med::refillBody(projected, med::supplyOf(projected, at.date()));
            refill[QStringLiteral("at")] = at.toMSecsSinceEpoch();
            refills.append(refill);
        }

        const auto toJson = [](const QJsonArray &a) {
            return QJniObject::fromString(QString::fromUtf8(QJsonDocument(a).toJson(QJsonDocument::Compact)));
        };
        QJniObject::callStaticMethod<void>(kBridge, "setSchedule",
                                           sig("Ljava/lang/String;Ljava/lang/String;", "V").constData(),
                                           context().object(), toJson(slotList).object<jstring>(),
                                           toJson(refills).object<jstring>());
    }

    void setTaken(const QString &doseKey, bool taken) override
    {
        QJniObject::callStaticMethod<void>(kBridge, "setTaken", sig("Ljava/lang/String;Z", "V").constData(),
                                           context().object(), QJniObject::fromString(doseKey).object<jstring>(),
                                           jboolean(taken));
    }

    QSet<QString> takenFromSystem() const override
    {
        const QJniObject result = QJniObject::callStaticMethod<jstring>(
            kBridge, "takenKeys", sig("", "Ljava/lang/String;").constData(), context().object());
        QSet<QString> keys;
        const QJsonArray array = QJsonDocument::fromJson(result.toString().toUtf8()).array();
        for (const QJsonValue &v : array)
            keys.insert(v.toString());
        return keys;
    }

    void testAlarm(int seconds) override
    {
        QJniObject::callStaticMethod<void>(kBridge, "testAlarm", sig("I", "V").constData(), context().object(),
                                           jint(seconds));
    }

    bool shareText(const QString &text) override
    {
        QJniObject::callStaticMethod<void>(kBridge, "shareText", sig("Ljava/lang/String;", "V").constData(),
                                           context().object(), QJniObject::fromString(text).object<jstring>());
        return true;
    }

    QString takeIncomingText() override
    {
        return QJniObject::callStaticMethod<jstring>(kBridge, "takeIncomingText",
                                                     sig("", "Ljava/lang/String;").constData(), context().object())
            .toString();
    }

    bool isMobile() const override { return true; }
    bool notificationsAllowed() const override { return callBool("notificationsAllowed"); }
    void requestNotificationPermission() override { callVoid("requestNotificationPermission"); }
    bool exactAlarmsAllowed() const override { return callBool("exactAlarmsAllowed"); }
    void openExactAlarmSettings() override { callVoid("openExactAlarmSettings"); }
    bool batteryUnrestricted() const override { return callBool("batteryUnrestricted"); }
    void openBatterySettings() override { callVoid("openBatterySettings"); }
};

} // namespace

std::unique_ptr<AlarmPlatform> createAlarmPlatform(AlarmPlatform::IsTaken)
{
    return std::make_unique<AndroidAlarms>();
}

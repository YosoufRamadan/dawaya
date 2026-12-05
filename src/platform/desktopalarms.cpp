#include "alarmplatform.h"

#include "schedule.h"

#include <QDateTime>
#include <QTimer>

namespace {

// Windows/macOS/Linux build used for development: alarms ring as a dialog while the app is open.
class DesktopAlarms final : public AlarmPlatform
{
public:
    explicit DesktopAlarms(IsTaken isTaken)
        : m_isTaken(std::move(isTaken))
        , m_lastCheck(QDateTime::currentDateTime())
    {
        m_timer.setInterval(5000);
        connect(&m_timer, &QTimer::timeout, this, &DesktopAlarms::check);
        m_timer.start();
    }

    void setSchedule(const QList<med::Medication> &medications) override { m_medications = medications; }

    void setTaken(const QString &, bool) override {}

    void testAlarm(int seconds) override
    {
        QTimer::singleShot(seconds * 1000, this, [this] {
            emit inAppAlarm(QStringLiteral("تجربة المنبه"),
                            QStringLiteral("لو شايف الرسالة دي يبقى المنبه شغال."), QString());
        });
    }

    void snooze(const QString &doseKey, const QString &title, const QString &body) override
    {
        QTimer::singleShot(med::kSnoozeMinutes * 60 * 1000, this, [=, this] {
            if (!m_isTaken(doseKey))
                emit inAppAlarm(title, body, doseKey);
        });
    }

private:
    void check()
    {
        const QDateTime now = QDateTime::currentDateTime();
        const QList<med::Alarm> due = med::alarmsBetween(m_medications, m_lastCheck, now);
        m_lastCheck = now;
        for (const med::Alarm &alarm : due) {
            if (alarm.kind == med::AlarmKind::After && m_isTaken(alarm.dose.key))
                continue;
            emit inAppAlarm(med::alarmTitle(alarm), med::alarmBody(alarm), alarm.dose.key);
        }
    }

    IsTaken m_isTaken;
    QList<med::Medication> m_medications;
    QDateTime m_lastCheck;
    QTimer m_timer;
};

} // namespace

std::unique_ptr<AlarmPlatform> createAlarmPlatform(AlarmPlatform::IsTaken isTaken)
{
    return std::make_unique<DesktopAlarms>(std::move(isTaken));
}

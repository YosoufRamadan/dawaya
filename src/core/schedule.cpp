#include "schedule.h"

#include "arabictext.h"

#include <algorithm>

namespace med {

QString doseKey(const QString &medId, const QDate &date, const QTime &time)
{
    return medId + u'|' + date.toString(Qt::ISODate) + u'|' + timeToString(time);
}

QList<Dose> dosesOn(const QList<Medication> &medications, const QDate &date)
{
    QList<Dose> doses;
    for (const Medication &m : medications) {
        const ScheduleVersion *schedule = m.scheduleOn(date);
        if (!schedule || !schedule->active || !(schedule->days & (1 << (date.dayOfWeek() - 1))))
            continue;
        if (m.endDate.isValid() && date > m.endDate)
            continue; // the course is over
        for (const QTime &t : schedule->times) {
            Dose d;
            d.key = doseKey(m.id, date, t);
            d.medId = m.id;
            d.name = m.name;
            d.dosage = m.dosage;
            d.notes = m.notes;
            d.when = QDateTime(date, t);
            doses.append(d);
        }
    }
    std::stable_sort(doses.begin(), doses.end(), [](const Dose &a, const Dose &b) {
        return a.when < b.when;
    });
    return doses;
}

QList<Alarm> alarmsBetween(const QList<Medication> &medications, const QDateTime &from, const QDateTime &to)
{
    QList<Alarm> alarms;
    if (!(from < to))
        return alarms;

    // A dose on the next day can ring before midnight, and one from the day before can ring after it.
    for (QDate day = from.date().addDays(-1); day <= to.date().addDays(1); day = day.addDays(1)) {
        for (const Dose &dose : dosesOn(medications, day)) {
            const Alarm candidates[] = {
                {dose, AlarmKind::Before, dose.when.addSecs(-kBeforeMinutes * 60)},
                {dose, AlarmKind::After, dose.when.addSecs(kAfterMinutes * 60)},
            };
            for (const Alarm &a : candidates) {
                if (a.trigger > from && a.trigger <= to)
                    alarms.append(a);
            }
        }
    }
    std::stable_sort(alarms.begin(), alarms.end(), [](const Alarm &a, const Alarm &b) {
        return a.trigger < b.trigger;
    });
    return alarms;
}

DoseStatus statusOf(const Dose &dose, const QDateTime &now, bool taken)
{
    if (taken)
        return DoseStatus::Taken;
    if (now < dose.when.addSecs(-kBeforeMinutes * 60))
        return DoseStatus::Upcoming;
    if (now <= dose.when.addSecs(kMissedAfterMinutes * 60))
        return DoseStatus::Due;
    return DoseStatus::Missed;
}

DaySummary summarizeDay(const QList<Medication> &medications, const QSet<QString> &taken,
                        const QDate &date, const QDateTime &now)
{
    DaySummary summary;
    bool anyMissed = false;
    for (const Dose &dose : dosesOn(medications, date)) {
        ++summary.total;
        const bool isTaken = taken.contains(dose.key);
        if (isTaken)
            ++summary.taken;
        if (statusOf(dose, now, isTaken) == DoseStatus::Missed)
            anyMissed = true;
    }

    if (summary.total == 0)
        summary.state = DayState::NoDoses;
    else if (date > now.date())
        summary.state = DayState::Future;
    else if (summary.taken == summary.total)
        summary.state = DayState::AllTaken;
    else if (!anyMissed)
        summary.state = DayState::InProgress;
    else
        summary.state = summary.taken > 0 ? DayState::SomeTaken : DayState::NoneTaken;
    return summary;
}

Supply supplyOf(const Medication &medication, const QDate &today)
{
    Supply s;
    s.tracked = medication.tracksStock();
    if (!s.tracked || !medication.active || medication.deleted)
        return s;

    int daysPerWeek = 0;
    for (int bit = 0; bit < 7; ++bit)
        daysPerWeek += (medication.days >> bit) & 1;
    s.perDay = medication.perDose * medication.times.size() * daysPerWeek / 7.0;
    if (s.perDay <= 0)
        return s;

    s.daysLeft = int(medication.stock / s.perDay + 1e-9);
    if (medication.endDate.isValid() && medication.endDate < today)
        return s; // course finished

    QDate lowOn = today.addDays(std::max(0, s.daysLeft - kRefillAlertDays));
    // If the course ends before the box runs low, there's nothing to buy.
    if (medication.endDate.isValid() && lowOn > medication.endDate)
        return s;
    if (medication.endDate.isValid()) {
        const int courseDaysLeft = int(today.daysTo(medication.endDate)) + 1;
        if (medication.stock + 1e-9 >= s.perDay * courseDaysLeft)
            return s;
    }
    s.lowOn = lowOn;
    s.low = s.daysLeft <= kRefillAlertDays;
    return s;
}

QString snoozeTitle(const QString &medName)
{
    return QStringLiteral("تذكير: %1").arg(medName);
}

QString refillTitle(const Medication &medication)
{
    if (medication.stock <= 0)
        return QStringLiteral("%1 خلص من العلبة").arg(medication.name);
    return QStringLiteral("%1 قرّب يخلص").arg(medication.name);
}

QString refillBody(const Medication &medication, const Supply &supply)
{
    if (medication.stock <= 0)
        return QStringLiteral("اشتري علبة جديدة وحدّث العدد في التطبيق.");
    return QStringLiteral("فاضل %1 في العلبة، يكفّي %2. اشتري علبة جديدة.")
        .arg(ar::amount(medication.stock), ar::daysCount(supply.daysLeft));
}

QString alarmTitle(const Alarm &alarm)
{
    if (alarm.kind == AlarmKind::Before)
        return QStringLiteral("ميعاد %1 كمان %2 دقايق").arg(alarm.dose.name).arg(kBeforeMinutes);
    return QStringLiteral("أخدت %1؟").arg(alarm.dose.name);
}

QString alarmBody(const Alarm &alarm)
{
    const QString time = ar::time12(alarm.dose.when.time());
    QString body;
    if (alarm.kind == AlarmKind::Before) {
        body = QStringLiteral("الساعة %1").arg(time);
        if (!alarm.dose.dosage.isEmpty())
            body = alarm.dose.dosage + QStringLiteral(" - ") + body;
    } else {
        body = QStringLiteral("ميعاده كان الساعة %1. لو أخدته دوس «أخدته».").arg(time);
    }
    if (!alarm.dose.notes.isEmpty())
        body += u'\n' + alarm.dose.notes;
    return body;
}

} // namespace med

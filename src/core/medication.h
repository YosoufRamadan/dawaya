#pragma once

#include <QDate>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QTime>
#include <QVariantMap>

namespace med {

// Days are stored as a bit mask: bit (Qt::DayOfWeek - 1), so Monday = bit 0 ... Sunday = bit 6.
constexpr int kEveryDay = 0x7F;

QString timeToString(const QTime &time);   // "08:30"
QTime timeFromString(const QString &text); // "08:30" -> QTime(8, 30)

// The schedule a medicine had from a given day on. Kept so past days in the calendar
// still show the doses that were due back then, even after the times change.
struct ScheduleVersion
{
    QDate from;
    QList<QTime> times;
    int days = kEveryDay;
    bool active = true;

    bool operator==(const ScheduleVersion &other) const = default;
};

struct Medication
{
    QString id;
    QString name;
    QString dosage; // e.g. "قرص واحد"
    QString notes;  // e.g. "بعد الأكل"

    // The current schedule.
    QList<QTime> times;
    int days = kEveryDay;
    bool active = true;

    // Deleted medicines stay in the file so the calendar keeps their history.
    bool deleted = false;

    // Pill box: how many are left (-1 = not tracked) and how many one dose uses.
    double stock = -1;
    double perDose = 1;

    // Last day of a limited course (e.g. 7 days of antibiotics). Invalid = no end.
    QDate endDate;

    bool tracksStock() const { return stock >= 0; }

    // The day the medicine was added (first schedule entry).
    QDate startDate() const { return history.isEmpty() ? QDate() : history.first().from; }

    // Taking a dose uses perDose from the box; un-taking puts it back. Never below zero.
    void useDose(bool taken);

    // Oldest first. The last entry always matches the current schedule (see recordSchedule).
    QList<ScheduleVersion> history;

    bool takesOn(int qtDayOfWeek) const { return days & (1 << (qtDayOfWeek - 1)); }

    // The schedule in force on that date, or nullptr before the medicine was added.
    const ScheduleVersion *scheduleOn(const QDate &date) const;

    // Call after changing times/days/active: the change applies from `today` on,
    // earlier days keep the old schedule. Two changes on the same day merge into one.
    void recordSchedule(const QDate &today);

    // Trims text, drops seconds/invalid/duplicate times and sorts them.
    void normalize();

    QJsonObject toJson() const;
    static Medication fromJson(const QJsonObject &object);

    // For QML: times are a list of "HH:mm" strings. History is not included.
    QVariantMap toVariant() const;
    static Medication fromVariant(const QVariantMap &map);

    bool operator==(const Medication &other) const = default;
};

} // namespace med

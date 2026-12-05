#pragma once

#include "medication.h"

#include <QDateTime>
#include <QList>
#include <QSet>
#include <QString>

namespace med {

// The two alarms of every dose. The Android side (AlarmStore.java) mirrors these numbers.
constexpr int kBeforeMinutes = 5;   // first alarm: 5 minutes before the dose
constexpr int kAfterMinutes = 5;    // second alarm: 5 minutes after, skipped if the dose was taken
constexpr int kMissedAfterMinutes = 30; // after this a dose that wasn't taken counts as missed
constexpr int kSnoozeMinutes = 10;  // "أجّل" on an alarm
constexpr int kRefillAlertDays = 3; // warn when the box lasts this many days or fewer
constexpr int kRefillAlertHour = 10; // refill reminder at 10:00

// Identifies one dose on one day: "<medId>|<yyyy-MM-dd>|<HH:mm>". Same format on Android.
QString doseKey(const QString &medId, const QDate &date, const QTime &time);

struct Dose
{
    QString key;
    QString medId;
    QString name;
    QString dosage;
    QString notes;
    QDateTime when;
};

enum class AlarmKind { Before, After };

struct Alarm
{
    Dose dose;
    AlarmKind kind;
    QDateTime trigger;
};

enum class DoseStatus { Upcoming, Due, Missed, Taken };

// All doses of active medicines on that date, sorted by time.
QList<Dose> dosesOn(const QList<Medication> &medications, const QDate &date);

// Every alarm whose trigger time is in (from, to], sorted by trigger time.
QList<Alarm> alarmsBetween(const QList<Medication> &medications, const QDateTime &from, const QDateTime &to);

DoseStatus statusOf(const Dose &dose, const QDateTime &now, bool taken);

// How a day looks in the calendar.
enum class DayState {
    NoDoses,    // nothing scheduled
    Future,     // a day still to come
    InProgress, // today, nothing missed so far
    AllTaken,
    SomeTaken,  // at least one taken and at least one missed
    NoneTaken,  // doses were due and none was taken
};

struct DaySummary
{
    int total = 0;
    int taken = 0;
    DayState state = DayState::NoDoses;
};

DaySummary summarizeDay(const QList<Medication> &medications, const QSet<QString> &taken,
                        const QDate &date, const QDateTime &now);

// How long the pill box lasts.
struct Supply
{
    bool tracked = false;
    double perDay = 0;   // average use per day
    int daysLeft = -1;   // whole days the box covers, -1 if unknown
    bool low = false;    // lasts kRefillAlertDays or fewer, and the course doesn't end first
    QDate lowOn;         // first day it counts as low (today if already low), invalid if never
};

Supply supplyOf(const Medication &medication, const QDate &today);

QString alarmTitle(const Alarm &alarm);
QString alarmBody(const Alarm &alarm);
QString snoozeTitle(const QString &medName);
QString refillTitle(const Medication &medication);
QString refillBody(const Medication &medication, const Supply &supply);

} // namespace med
